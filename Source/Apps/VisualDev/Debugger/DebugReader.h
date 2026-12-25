////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGREADER_H_
#define _DEBUGREADER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads the numbers of debug information, one after another. After the end there are only zeros, and IsOK() is false.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/STDLib.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class DebugReader {
public:
	DebugReader(const byte *pData, uint uBytes, uint uStart = 0)
	{
		this->pData = pData;
		this->uBytes = uBytes;
		this->bOK = uStart <= uBytes;
		this->uPlace = this->bOK ? uStart : uBytes;
	}

	bool IsOK(void) const { return this->bOK; }
	bool AtEnd(void) const { return this->uPlace >= this->uBytes; }
	uint Place(void) const { return this->uPlace; }
	const byte *Here(void) const { return this->pData + this->uPlace; }

	void Skip(ui64 uCount)
	{
		if(uCount > this->uBytes - this->uPlace)
		{
			this->bOK = false;
			this->uPlace = this->uBytes;
			return;
		}
		this->uPlace += (uint)uCount;
	}

	//1 to 8 bytes.
	ui64 Number(uint uSize)
	{
		ui64 uValue = 0;
		if(uSize > this->uBytes - this->uPlace)
		{
			this->bOK = false;
			this->uPlace = this->uBytes;
			return 0;
		}
		for(uint uByte = 0; uByte < uSize; uByte++)
		{
			uValue |= (ui64)this->pData[this->uPlace++] << (uByte * 8);
		}
		return uValue;
	}

	si64 Signed(uint uSize)
	{
		const uint uShift = 64 - uSize * 8;
		return (si64)(this->Number(uSize) << uShift) >> uShift;
	}

	//Of any length, 7 bits in each byte.
	ui64 Unsigned(void)
	{
		ui64 uValue = 0;
		for(uint uShift = 0;; uShift += 7)
		{
			const byte uByte = (byte)this->Number(1);
			uValue |= (uShift < 64) ? (ui64)(uByte & 0x7F) << uShift : 0;
			if(!(uByte & 0x80))
			{
				return uValue;
			}
		}
	}

	si64 SignedAny(void)
	{
		ui64 uValue = 0;
		for(uint uShift = 0;;)
		{
			const byte uByte = (byte)this->Number(1);
			uValue |= (uShift < 64) ? (ui64)(uByte & 0x7F) << uShift : 0;
			uShift += 7;
			if(!(uByte & 0x80))
			{
				return (si64)(((uByte & 0x40) && uShift < 64) ? uValue | (~(ui64)0 << uShift) : uValue);
			}
		}
	}

	const char *Text(void)
	{
		const uint uStart = this->uPlace;
		while(this->uPlace < this->uBytes && this->pData[this->uPlace])
		{
			this->uPlace++;
		}
		if(this->uPlace >= this->uBytes)
		{
			this->bOK = false;
			return "";
		}
		this->uPlace++;
		return (const char *)this->pData + uStart;
	}

	//The length of a unit, which also says how large the offsets in it are.
	ui64 Length(bool *pb64)
	{
		const ui64 uLength = this->Number(4);
		*pb64 = uLength == 0xFFFFFFFFu;
		return *pb64 ? this->Number(8) : uLength;
	}

private:
	const byte *pData;
	uint uBytes;
	uint uPlace;
	bool bOK;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
