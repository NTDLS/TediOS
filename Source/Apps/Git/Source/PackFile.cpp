////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PACKFILE_CPP_
#define _GIT_PACKFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The classes of PackFile.h. A pack comes from someone else, so nothing in it is trusted.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PackFile.h"
#include "../../../Common/Crc32.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WINDOW_SIZE		65536
#define INDEX_FANOUT	8								//Where it starts, after the signature and version...
#define INDEX_IDS		(INDEX_FANOUT + 256 * 4)		//...and where the ids are. Then come the checksums and the offsets.
#define INDEX_LARGE		0x80000000u						//The offset is in the table with 64 bits.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PackReader::PackReader(void)
{
	this->uFileSize = 0;
	this->pWindow = NULL;
	this->uWindowStart = 0;
	this->uWindowSize = 0;
	this->uPosition = 0;
	this->uCrc = 0;
	this->bStream = false;
	memset(&this->Stream, 0, sizeof(this->Stream));
}

PackReader::~PackReader(void)
{
	this->Close();
	if(this->bStream)
	{
		inflateEnd(&this->Stream);
	}
	free(this->pWindow);
}

bool PackReader::Open(const char *sPath)
{
	if(!this->Input.Open(sPath, FILE_READ))
	{
		return FailFile("Could not open", sPath);
	}
	this->uFileSize = this->Input.Size();
	this->uWindowSize = 0;
	this->uPosition = 0;
	if(!this->pWindow)
	{
		this->pWindow = (byte *)Allocate(NULL, WINDOW_SIZE);
	}
	if(!this->bStream)
	{
		this->Stream.zalloc = AllocateForZlib;
		this->Stream.zfree = FreeForZlib;
		if(inflateInit(&this->Stream) != Z_OK)
		{
			return Fail("There is not enough memory.");
		}
		this->bStream = true;
	}
	return true;
}

void PackReader::Close(void)
{
	this->Input.Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The next byte to read is the one at uOffset.
bool PackReader::GoTo(ui64 uOffset)
{
	this->uCrc = 0;
	if(uOffset >= this->uFileSize)
	{
		return Fail("A pack is damaged: something is past its end.");
	}
	if(uOffset >= this->uWindowStart && uOffset < this->uWindowStart + this->uWindowSize)
	{
		this->uPosition = (uint)(uOffset - this->uWindowStart);
		return true;
	}
	this->uWindowStart = uOffset;
	this->uWindowSize = 0;
	this->uPosition = 0;
	return this->Fill();
}

//Makes sure that there is something to read in the window.
bool PackReader::Fill(void)
{
	if(this->uPosition < this->uWindowSize)
	{
		return true;
	}
	this->uWindowStart += this->uWindowSize;
	this->uWindowSize = 0;
	this->uPosition = 0;
	const uint uRead = this->Input.Seek(this->uWindowStart) ? this->Input.Read(this->pWindow, WINDOW_SIZE) : FILE_ERROR;
	if(uRead == 0 || uRead == FILE_ERROR)
	{
		return uRead ? Fail("A pack could not be read: %s", FileSystem::LastErrorText()) : Fail("A pack is damaged: its end is missing.");
	}
	this->uWindowSize = uRead;
	return true;
}

//These bytes were used.
void PackReader::Take(uint uBytes)
{
	this->uCrc = Crc32(this->uCrc, this->pWindow + this->uPosition, uBytes);
	this->uPosition += uBytes;
}

bool PackReader::ReadByte(byte *pOut)
{
	if(!this->Fill())
	{
		return false;
	}
	*pOut = this->pWindow[this->uPosition];
	this->Take(1);
	return true;
}

bool PackReader::ReadAt(ui64 uOffset, void *pOut, uint uBytes)
{
	if(!this->GoTo(uOffset))
	{
		return false;
	}
	for(uint uDone = 0; uDone < uBytes; uDone++)
	{
		if(!this->ReadByte((byte *)pOut + uDone))
		{
			return false;
		}
	}
	return true;
}

bool PackReader::ReadHeader(uint *pCount)
{
	byte uHeader[PACK_HEADER_SIZE];
	if(this->uFileSize < PACK_HEADER_SIZE + ID_BYTES || !this->ReadAt(0, uHeader, sizeof(uHeader)))
	{
		return Fail("The pack is not complete.");
	}
	const uint uVersion = GetBig32(uHeader + 4);
	if(CompareBytes(uHeader, "PACK", 4) != 0 || (uVersion != 2 && uVersion != 3))
	{
		return Fail("This is not a pack that Git can read.");
	}
	*pCount = GetBig32(uHeader + 8);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PackReader::ReadEntry(ui64 uOffset, PACKENTRY *pEntry, ByteBuffer *pData)
{
	byte uByte;
	if(!this->GoTo(uOffset) || !this->ReadByte(&uByte))
	{
		return false;
	}

	//The type and the size: 4 bits in the first byte, 7 in each that follows.
	pEntry->uType = (uByte >> 4) & 7;
	pEntry->uBase = 0;
	ui64 uSize = uByte & 15;
	for(uint uShift = 4; uByte & 0x80; uShift += 7)
	{
		if(uShift > 40 || !this->ReadByte(&uByte))
		{
			return Fail("A pack is damaged: the size of an object is not valid.");
		}
		uSize |= (ui64)(uByte & 0x7F) << uShift;
	}
	if(uSize > MAX_OBJECT_SIZE)
	{
		return Fail("The pack has an object that is too large for this version of Git.");
	}
	pEntry->uSize = (uint)uSize;

	if(pEntry->uType == DELTA_OFFSET)
	{
		ui64 uBack = 0;
		uint uBytes = 0;
		do {
			if(++uBytes > 9 || !this->ReadByte(&uByte))
			{
				return Fail("A pack is damaged: a delta is not valid.");
			}
			uBack = (uBytes == 1) ? (uByte & 0x7F) : (((uBack + 1) << 7) | (uByte & 0x7F));
		} while(uByte & 0x80);
		if(uBack == 0 || uBack >= uOffset)
		{
			return Fail("A pack is damaged: a delta has no base.");
		}
		pEntry->uBase = uOffset - uBack;
	}
	else if(pEntry->uType == DELTA_ID)
	{
		for(uint uIndex = 0; uIndex < ID_BYTES; uIndex++)
		{
			if(!this->ReadByte(&pEntry->BaseId.uBytes[uIndex]))
			{
				return false;
			}
		}
	}
	else if(pEntry->uType < OBJECT_COMMIT || pEntry->uType > OBJECT_TAG)
	{
		return Fail("A pack is damaged: an object has an unknown type.");
	}

	//One byte more than it should need, to notice when it is larger.
	pData->SetSize((size_t)pEntry->uSize + 1);
	inflateReset(&this->Stream);
	this->Stream.next_out = pData->Data();
	this->Stream.avail_out = pEntry->uSize + 1;
	int iResult = Z_OK;
	while(iResult == Z_OK)
	{
		if(!this->Fill())
		{
			return false;
		}
		const uint uAvailable = this->uWindowSize - this->uPosition;
		this->Stream.next_in = this->pWindow + this->uPosition;
		this->Stream.avail_in = uAvailable;
		iResult = inflate(&this->Stream, Z_NO_FLUSH);
		this->Take(uAvailable - this->Stream.avail_in);
	}
	if(iResult != Z_STREAM_END || this->Stream.avail_out != 1)
	{
		return Fail("A pack is damaged: an object could not be decompressed.");
	}
	pData->SetSize(pEntry->uSize);
	pEntry->uCrc = this->uCrc;
	pEntry->uNext = this->uWindowStart + this->uPosition;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A size at the start of a delta. False if it goes past the end.
static bool ReadDeltaSize(const byte **ppFrom, const byte *pEnd, ui64 *pOut)
{
	*pOut = 0;
	for(uint uShift = 0; uShift < 42 && *ppFrom < pEnd; uShift += 7)
	{
		const byte uByte = *(*ppFrom)++;
		*pOut |= (ui64)(uByte & 0x7F) << uShift;
		if(!(uByte & 0x80))
		{
			return true;
		}
	}
	return false;
}

bool ApplyDelta(const ByteBuffer *pBase, const ByteBuffer *pDelta, ByteBuffer *pOut)
{
	static const char sDamaged[] = "A pack is damaged: a delta is not valid.";
	const byte *pFrom = pDelta->Data();
	const byte *pEnd = pFrom + pDelta->Size();
	ui64 uBaseSize, uSize;
	if(!ReadDeltaSize(&pFrom, pEnd, &uBaseSize) || !ReadDeltaSize(&pFrom, pEnd, &uSize) || uBaseSize != pBase->Size()
		|| uSize > MAX_OBJECT_SIZE)
	{
		return Fail(sDamaged);
	}

	pOut->SetSize((size_t)uSize);
	size_t uDone = 0;
	while(pFrom < pEnd)
	{
		const byte uCommand = *pFrom++;
		if(uCommand & 0x80)
		{
			//Copy a part of the base. The lower bits say which bytes of the offset and the size follow.
			uint uOffset = 0;
			uint uBytes = 0;
			for(uint uBit = 0; uBit < 7; uBit++)
			{
				if(uCommand & (1 << uBit))
				{
					if(pFrom >= pEnd)
					{
						return Fail(sDamaged);
					}
					if(uBit < 4)
					{
						uOffset |= (uint)*pFrom++ << (uBit * 8);
					}
					else{
						uBytes |= (uint)*pFrom++ << ((uBit - 4) * 8);
					}
				}
			}
			uBytes = uBytes ? uBytes : 0x10000;
			if((ui64)uOffset + uBytes > uBaseSize || uDone + uBytes > uSize)
			{
				return Fail(sDamaged);
			}
			memcpy(pOut->Data() + uDone, pBase->Data() + uOffset, uBytes);
			uDone += uBytes;
		}
		else{
			//New bytes, 0 is reserved.
			if(!uCommand || uCommand > pEnd - pFrom || uDone + uCommand > uSize)
			{
				return Fail(sDamaged);
			}
			memcpy(pOut->Data() + uDone, pFrom, uCommand);
			pFrom += uCommand;
			uDone += uCommand;
		}
	}
	return uDone == uSize || Fail(sDamaged);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PackFile::PackFile(void)
{
	this->uCount = 0;
}

PackFile::~PackFile(void)
{
}

bool PackFile::Open(const char *sIndexPath)
{
	if(!ReadFile(sIndexPath, &this->Index))
	{
		return false;
	}
	const byte *pIndex = this->Index.Data();
	if(this->Index.Size() < INDEX_IDS + 2 * ID_BYTES || GetBig32(pIndex) != 0xFF744F63u || GetBig32(pIndex + 4) != 2)
	{
		return Fail("%s is not an index that Git can read.", sIndexPath);
	}
	this->uCount = GetBig32(pIndex + INDEX_FANOUT + 255 * 4);
	uint uLast = 0;
	for(uint uFirst = 0; uFirst < 256; uFirst++)
	{
		const uint uHere = GetBig32(pIndex + INDEX_FANOUT + uFirst * 4);
		if(uHere < uLast)
		{
			return Fail("%s is damaged.", sIndexPath);
		}
		uLast = uHere;
	}
	if((ui64)INDEX_IDS + (ui64)this->uCount * (ID_BYTES + 8) + 2 * ID_BYTES > this->Index.Size())
	{
		return Fail("%s is damaged.", sIndexPath);
	}

	char sPack[APPLICATION_MAX_PATH];
	snprintf(sPack, sizeof(sPack) - 1, "%s", sIndexPath);
	strcpy(sPack + strlen(sPack) - 3, "pack");
	return this->Reader.Open(sPack);
}

void PackFile::GetId(uint uIndex, OBJECTID *pOut) const
{
	memcpy(pOut->uBytes, this->Index.Data() + INDEX_IDS + (size_t)uIndex * ID_BYTES, ID_BYTES);
}

uint PackFile::LowerBound(const OBJECTID *pId) const
{
	const byte *pFanout = this->Index.Data() + INDEX_FANOUT;
	const byte uFirst = pId->uBytes[0];
	uint uLow = uFirst ? GetBig32(pFanout + (uFirst - 1) * 4) : 0;
	uint uHigh = GetBig32(pFanout + uFirst * 4);
	while(uLow < uHigh)
	{
		const uint uMiddle = uLow + (uHigh - uLow) / 2;
		if(CompareBytes(this->Index.Data() + INDEX_IDS + (size_t)uMiddle * ID_BYTES, pId, ID_BYTES) < 0)
		{
			uLow = uMiddle + 1;
		}
		else{
			uHigh = uMiddle;
		}
	}
	return uLow;
}

bool PackFile::Find(const OBJECTID *pId, ui64 *pOffset) const
{
	const uint uIndex = this->LowerBound(pId);
	OBJECTID Found;
	if(uIndex >= this->uCount)
	{
		return false;
	}
	this->GetId(uIndex, &Found);
	if(!SameId(&Found, pId))
	{
		return false;
	}
	const size_t uOffsets = INDEX_IDS + (size_t)this->uCount * (ID_BYTES + 4);
	const uint uOffset = GetBig32(this->Index.Data() + uOffsets + (size_t)uIndex * 4);
	*pOffset = uOffset;
	if(uOffset & INDEX_LARGE)
	{
		const size_t uLarge = uOffsets + (size_t)this->uCount * 4 + (size_t)(uOffset & ~INDEX_LARGE) * 8;
		if(uLarge + 8 + 2 * ID_BYTES > this->Index.Size())
		{
			return false;
		}
		*pOffset = GetBig64(this->Index.Data() + uLarge);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
