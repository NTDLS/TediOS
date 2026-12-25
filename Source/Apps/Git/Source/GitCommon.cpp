////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_GITCOMMON_CPP_
#define _GIT_GITCOMMON_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of GitCommon.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitCommon.h"
#include "../../../Common/SHA1/SHA1.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FAIL_SIZE		1024
#define FORMAT_SIZE		2048
#define HASH_PIECE		65536

static char gsFail[FAIL_SIZE];

static const char *const gTypes[] = { "", "commit", "tree", "blob", "tag" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Fail(const char *sFormat, ...)
{
	va_list args;
	va_start(args, sFormat);
	vsnprintf(gsFail, sizeof(gsFail), sFormat, args);
	va_end(args);
	return false;
}

bool FailFile(const char *sWhat, const char *sPath)
{
	const char *sReason = FileSystem::LastErrorText();
	return Fail("%s %s: %s", sWhat, sPath, sReason);
}

const char *FailText(void)
{
	return gsFail[0] ? gsFail : "It failed.";
}

bool Cancelled(void)
{
	if(!Keyboard::KillCommand())
	{
		return false;
	}
	Fail("Cancelled.");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Allocate(void *pOld, size_t uBytes)
{
	void *pNew = realloc(pOld, uBytes ? uBytes : 1);
	if(!pNew)
	{
		printf("\nThere is not enough memory.\n");
		Exit(1);
	}
	return pNew;
}

char *CopyOf(const char *pText, uint uLength)
{
	char *sNew = (char *)Allocate(NULL, (size_t)uLength + 1);
	memcpy(sNew, pText, uLength);
	sNew[uLength] = '\0';
	return sNew;
}

char *CopyOf(const char *sText)
{
	return CopyOf(sText, strlen(sText));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int HexDigit(char c)
{
	return (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
}

bool ParseId(const char *sText, OBJECTID *pOut)
{
	for(uint uByte = 0; uByte < ID_BYTES; uByte++)
	{
		const int iHigh = HexDigit(sText[uByte * 2]);
		const int iLow = (iHigh < 0) ? -1 : HexDigit(sText[uByte * 2 + 1]);
		if(iLow < 0)
		{
			return false;
		}
		pOut->uBytes[uByte] = (byte)(iHigh * 16 + iLow);
	}
	return true;
}

char *FormatId(const OBJECTID *pId, char *sOut)
{
	static const char sDigits[] = "0123456789abcdef";
	for(uint uByte = 0; uByte < ID_BYTES; uByte++)
	{
		sOut[uByte * 2] = sDigits[pId->uBytes[uByte] >> 4];
		sOut[uByte * 2 + 1] = sDigits[pId->uBytes[uByte] & 15];
	}
	sOut[ID_BYTES * 2] = '\0';
	return sOut;
}

char *FormatShortId(const OBJECTID *pId, char *sOut)
{
	FormatId(pId, sOut);
	sOut[ID_SHORT] = '\0';
	return sOut;
}

int CompareBytes(const void *pFirst, const void *pSecond, size_t uBytes)
{
	const byte *p1 = (const byte *)pFirst;
	const byte *p2 = (const byte *)pSecond;
	for(size_t uByte = 0; uByte < uBytes; uByte++)
	{
		if(p1[uByte] != p2[uByte])
		{
			return (int)p1[uByte] - (int)p2[uByte];
		}
	}
	return 0;
}

int ComparePaths(const char *sFirst, const char *sSecond)
{
	while(*sFirst && *sFirst == *sSecond)
	{
		sFirst++;
		sSecond++;
	}
	return (int)(byte)*sFirst - (int)(byte)*sSecond;
}

bool IsZeroId(const OBJECTID *pId)
{
	for(uint uByte = 0; uByte < ID_BYTES; uByte++)
	{
		if(pId->uBytes[uByte])
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint TypeOf(const char *sName)
{
	for(uint uType = OBJECT_COMMIT; uType <= OBJECT_TAG; uType++)
	{
		if(strcmp(sName, gTypes[uType]) == 0)
		{
			return uType;
		}
	}
	return OBJECT_NONE;
}

const char *TypeName(uint uType)
{
	return gTypes[uType <= OBJECT_TAG ? uType : 0];
}

bool IsModule(uint uMode)
{
	return (uMode & MODE_KIND) == MODE_MODULE;
}

bool IsTree(uint uMode)
{
	return (uMode & MODE_KIND) == MODE_TREE;
}

char *FormatMode(uint uMode, char *sOut)
{
	for(uint uDigit = 0; uDigit < 6; uDigit++)
	{
		sOut[uDigit] = (char)('0' + ((uMode >> (15 - uDigit * 3)) & 7));
	}
	sOut[6] = '\0';
	return sOut;
}

uint GetBig32(const byte *pFrom)
{
	return ((uint)pFrom[0] << 24) | ((uint)pFrom[1] << 16) | ((uint)pFrom[2] << 8) | pFrom[3];
}

ui64 GetBig64(const byte *pFrom)
{
	return ((ui64)GetBig32(pFrom) << 32) | GetBig32(pFrom + 4);
}

void PutBig32(byte *pTo, uint uValue)
{
	pTo[0] = (byte)(uValue >> 24);
	pTo[1] = (byte)(uValue >> 16);
	pTo[2] = (byte)(uValue >> 8);
	pTo[3] = (byte)uValue;
}

uint ParseNumber(const char *sText, uint uDefault)
{
	uint uValue = 0;
	if(!*sText)
	{
		return uDefault;
	}
	for(; *sText; sText++)
	{
		if(*sText < '0' || *sText > '9' || uValue > 400000000)
		{
			return uDefault;
		}
		uValue = uValue * 10 + (uint)(*sText - '0');
	}
	return uValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ByteBuffer::ByteBuffer(void)
{
	this->pData = NULL;
	this->uSize = 0;
	this->uRoom = 0;
}

ByteBuffer::~ByteBuffer(void)
{
	free(this->pData);
}

void ByteBuffer::Reserve(size_t uNeeded)
{
	if(uNeeded + 1 > this->uRoom)
	{
		const size_t uDouble = this->uRoom * 2;
		this->uRoom = (uNeeded + 1 > uDouble) ? uNeeded + 1 : uDouble;
		this->pData = (byte *)Allocate(this->pData, this->uRoom);
		this->pData[this->uSize] = 0;
	}
}

void ByteBuffer::SetSize(size_t uNewSize)
{
	this->Reserve(uNewSize);
	this->uSize = uNewSize;
	this->pData[uNewSize] = 0;
}

void ByteBuffer::Add(const void *pBytes, size_t uBytes)
{
	const size_t uOld = this->uSize;
	this->SetSize(uOld + uBytes);
	memcpy(this->pData + uOld, pBytes, uBytes);
}

void ByteBuffer::AddText(const char *sText)
{
	this->Add(sText, strlen(sText));
}

void ByteBuffer::AddByte(byte uByte)
{
	this->Add(&uByte, 1);
}

void ByteBuffer::AddFormat(const char *sFormat, ...)
{
	char sText[FORMAT_SIZE];
	va_list args;
	va_start(args, sFormat);
	vsnprintf(sText, sizeof(sText), sFormat, args);
	va_end(args);
	this->AddText(sText);
}

void ByteBuffer::Remove(size_t uFrom, size_t uBytes)
{
	memmove(this->pData + uFrom, this->pData + uFrom + uBytes, this->uSize - uFrom - uBytes);
	this->SetSize(this->uSize - uBytes);
}

void ByteBuffer::Insert(size_t uAt, const char *sText)
{
	const size_t uLength = strlen(sText);
	const size_t uOld = this->uSize;
	this->SetSize(uOld + uLength);
	memmove(this->pData + uAt + uLength, this->pData + uAt, uOld - uAt);
	memcpy(this->pData + uAt, sText, uLength);
}

void ByteBuffer::Clear(void)
{
	this->uSize = 0;
	if(this->pData)
	{
		this->pData[0] = 0;
	}
}

void ByteBuffer::Free(void)
{
	free(this->pData);
	this->pData = NULL;
	this->uSize = 0;
	this->uRoom = 0;
}

void ByteBuffer::Swap(ByteBuffer *pOther)
{
	byte *pOldData = this->pData;
	const size_t uOldSize = this->uSize;
	const size_t uOldRoom = this->uRoom;
	this->pData = pOther->pData;
	this->uSize = pOther->uSize;
	this->uRoom = pOther->uRoom;
	pOther->pData = pOldData;
	pOther->uSize = uOldSize;
	pOther->uRoom = uOldRoom;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextList::Clear(void)
{
	for(uint uIndex = 0; uIndex < this->List.Count(); uIndex++)
	{
		free(this->List[uIndex]);
	}
	this->List.Cut(0);
}

static int CompareTexts(char *const *pFirst, char *const *pSecond)
{
	return ComparePaths(*pFirst, *pSecond);
}

void TextList::Sort(void)
{
	this->List.Sort(CompareTexts);
}

bool TextList::Has(const char *sText) const
{
	for(uint uIndex = 0; uIndex < this->List.Count(); uIndex++)
	{
		if(strcmp(this->List[uIndex], sText) == 0)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

IdTable::IdTable(void)
{
	this->pSlots = NULL;
	this->uSlots = 0;
}

IdTable::~IdTable(void)
{
	free(this->pSlots);
}

void IdTable::Clear(void)
{
	this->Ids.Cut(0);
	free(this->pSlots);
	this->pSlots = NULL;
	this->uSlots = 0;
}

//Where the id is, or the free place where it belongs. An id is a hash already.
uint IdTable::Slot(const OBJECTID *pId) const
{
	uint uSlot = GetBig32(pId->uBytes) & (this->uSlots - 1);
	while(this->pSlots[uSlot] && !SameId(&this->Ids[this->pSlots[uSlot] - 1], pId))
	{
		uSlot = (uSlot + 1) & (this->uSlots - 1);
	}
	return uSlot;
}

int IdTable::Find(const OBJECTID *pId) const
{
	return this->uSlots ? (int)this->pSlots[this->Slot(pId)] - 1 : -1;
}

uint IdTable::Add(const OBJECTID *pId)
{
	if((this->Ids.Count() + 1) * 2 > this->uSlots)
	{
		this->uSlots = this->uSlots ? this->uSlots * 2 : 64;
		this->pSlots = (uint *)Allocate(this->pSlots, (size_t)this->uSlots * sizeof(uint));
		memset(this->pSlots, 0, (size_t)this->uSlots * sizeof(uint));
		for(uint uIndex = 0; uIndex < this->Ids.Count(); uIndex++)
		{
			this->pSlots[this->Slot(&this->Ids[uIndex])] = uIndex + 1;
		}
	}
	const uint uSlot = this->Slot(pId);
	if(!this->pSlots[uSlot])
	{
		this->Ids.Add(*pId);
		this->pSlots[uSlot] = this->Ids.Count();
	}
	return this->pSlots[uSlot] - 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ReadFile(const char *sPath, ByteBuffer *pOut)
{
	pOut->Clear();
	File Input;
	if(!Input.Open(sPath, FILE_READ))
	{
		return FailFile("Could not open", sPath);
	}
	const ui64 uSize = Input.Size();
	if(uSize > MAX_OBJECT_SIZE)
	{
		return Fail("%s is too large.", sPath);
	}
	pOut->SetSize((size_t)uSize);
	if(uSize && Input.Read(pOut->Data(), (uint)uSize) != (uint)uSize)
	{
		return FailFile("Could not read", sPath);
	}
	return true;
}

bool SaveFile(const char *sPath, const void *pData, size_t uBytes)
{
	char sTemporary[APPLICATION_MAX_PATH];
	if(!MakeDirectoriesFor(sPath))
	{
		return false;
	}
	if(!FileSystem::MakeTemporary(sPath, sTemporary))
	{
		return Fail("The path is too long: %s", sPath);
	}
	File Output;
	bool bOk = Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE)
		&& (!uBytes || Output.Write(pData, (uint)uBytes) == (uint)uBytes);
	if(!bOk)
	{
		FailFile("Could not write", sPath);
	}
	Output.Close();
	if(bOk && !FileSystem::Replace(sTemporary, sPath))
	{
		bOk = FailFile("Could not write", sPath);
	}
	if(!bOk)
	{
		FileSystem::DeleteFile(sTemporary);
	}
	return bOk;
}

bool FileExists(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info);
}

bool DirectoryExists(const char *sPath)
{
	SYSFILEINFO Info;
	return strlen(sPath) <= 3 || (FileSystem::GetFileInfo(sPath, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY));
}

bool MakeDirectories(const char *sPath)
{
	if(DirectoryExists(sPath) || FileSystem::CreateDirectory(sPath))
	{
		return true;
	}
	//One of those that it is in does not exist either, from "C:\" on.
	char sPart[APPLICATION_MAX_PATH];
	for(uint uEnd = 3; ; uEnd++)
	{
		if(sPath[uEnd] == '\\' || !sPath[uEnd])
		{
			memcpy(sPart, sPath, uEnd);
			sPart[uEnd] = '\0';
			if(!DirectoryExists(sPart) && !FileSystem::CreateDirectory(sPart))
			{
				return FailFile("Could not create the directory", sPart);
			}
			if(!sPath[uEnd])
			{
				return true;
			}
		}
	}
}

bool MakeDirectoriesFor(const char *sPath)
{
	char sDirectory[APPLICATION_MAX_PATH];
	const int iEnd = LastIndexOf(sPath, '\\');
	if(iEnd < 3)
	{
		return true;
	}
	memcpy(sDirectory, sPath, iEnd);
	sDirectory[iEnd] = '\0';
	return MakeDirectories(sDirectory);
}

bool JoinPath(char *sOut, const char *sDirectory, const char *sName)
{
	const uint uLength = strlen(sDirectory);
	const char *sBetween = (uLength && sDirectory[uLength - 1] == '\\') ? "" : "\\";
	if((uint)snprintf(sOut, APPLICATION_MAX_PATH, "%s%s%s", sDirectory, *sName ? sBetween : "", sName) >= APPLICATION_MAX_PATH)
	{
		return Fail("The path is too long: %s", sName);
	}
	for(char *sChar = sOut + uLength; *sChar; sChar++)
	{
		if(*sChar == '/')
		{
			*sChar = '\\';
		}
	}
	return true;
}

uint FileTimeNumber(const SYSFILETIME *pTime)
{
	if(!pTime->uMonth)
	{
		return 0;
	}
	return (uint)DayNumber(pTime->uYear, pTime->uMonth, pTime->uDay) * 86400 + pTime->uHour * 3600u + pTime->uMinute * 60u + pTime->uSecond;
}

uint CurrentTime(int *pOffset)
{
	SystemDate Date;
	SystemDate Later;
	SystemTime Time;
	GetDate(&Date);
	GetTime(&Time);
	GetDate(&Later);
	if(Later.Date != Date.Date)
	{
		GetTime(&Time);	//Midnight was in between.
	}
	const uint uLocal = (uint)DayNumber(Later.Year, Later.Month, Later.Date) * 86400 + Time.Hour * 3600u + Time.Minute * 60u + Time.Second;
	const Preferences Prefs;
	int iOffset = Prefs.UtcOffset(uLocal);
	iOffset = Prefs.UtcOffset(uLocal - (uint)(iOffset * 60));	//Around the start of summer time the first one can be wrong.
	*pOffset = iOffset;
	return uLocal - (uint)(iOffset * 60);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void HashObject(uint uType, const void *pData, size_t uBytes, OBJECTID *pOut)
{
	char sHeader[64];
	const uint uHeader = (uint)snprintf(sHeader, sizeof(sHeader), "%s %u", TypeName(uType), (uint)uBytes) + 1;
	SHA1_CTX Context;
	SHA1Init(&Context);
	SHA1Update(&Context, (const unsigned char *)sHeader, uHeader);
	SHA1Update(&Context, (const unsigned char *)pData, (uint)uBytes);
	SHA1Final(pOut->uBytes, &Context);
}

bool HashFile(const char *sPath, OBJECTID *pOut)
{
	File Input;
	if(!Input.Open(sPath, FILE_READ))
	{
		return FailFile("Could not open", sPath);
	}
	const ui64 uSize = Input.Size();
	if(uSize > MAX_OBJECT_SIZE)
	{
		return Fail("%s is too large.", sPath);
	}
	char sHeader[64];
	const uint uHeader = (uint)snprintf(sHeader, sizeof(sHeader), "blob %u", (uint)uSize) + 1;
	SHA1_CTX Context;
	SHA1Init(&Context);
	SHA1Update(&Context, (const unsigned char *)sHeader, uHeader);

	byte *pPiece = (byte *)Allocate(NULL, HASH_PIECE);
	ui64 uDone = 0;
	uint uRead;
	while(uDone < uSize && (uRead = Input.Read(pPiece, HASH_PIECE)) != 0 && uRead != FILE_ERROR)
	{
		SHA1Update(&Context, pPiece, uRead);
		uDone += uRead;
	}
	free(pPiece);
	if(uDone != uSize)
	{
		return FailFile("Could not read", sPath);
	}
	SHA1Final(pOut->uBytes, &Context);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
