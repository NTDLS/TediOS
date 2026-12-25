////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOUND_WAVEFILE_CPP_
#define _SOUND_WAVEFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WaveFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "WaveFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BUFFER_FRAMES		4096
#define MAX_CHANNELS		8
#define MIN_RATE			1000
#define MAX_RATE			384000

#define FORMAT_PCM			1
#define FORMAT_FLOAT		3
#define FORMAT_EXTENSIBLE	0xFFFE		//The real one comes later.
#define FORMAT_BYTES		26			//Up to there.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Word(const byte *pIn)
{
	return pIn[0] | (pIn[1] << 8);
}

static uint Dword(const byte *pIn)
{
	return Word(pIn) | (Word(pIn + 2) << 16);
}

WaveFile::WaveFile(void)
{
	this->pBuffer = NULL;
	this->Close();
}

WaveFile::~WaveFile(void)
{
	this->Close();
}

void WaveFile::Close(void)
{
	this->Data.Close();
	free(this->pBuffer);
	this->pBuffer = NULL;
	this->sError = "";
	this->uRate = 0;
	this->uChannels = 0;
	this->uBits = 0;
	this->bFloat = false;
	this->uFrameBytes = 0;
	this->uStart = 0;
	this->uFileFrames = 0;
	this->uFrames = 0;
	this->uPosition = 0;
	this->uBuffered = 0;
	this->uInBuffer = 0;
}

bool WaveFile::Fail(const char *sText)
{
	this->Close();
	this->sError = sText;
	return false;
}

bool WaveFile::Open(const char *sPath)
{
	this->Close();
	if(!this->Data.Open(sPath, FILE_READ))
	{
		return this->Fail("The file could not be read.");
	}
	if(!this->ReadHeader())
	{
		return false;
	}
	this->pBuffer = (byte *)malloc(BUFFER_FRAMES * this->uFrameBytes);
	return this->pBuffer || this->Fail("There is not enough memory.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The "fmt " part.
bool WaveFile::ReadFormat(uint uBytes)
{
	byte Format[FORMAT_BYTES];
	memset(Format, 0, sizeof(Format));
	uBytes = (uBytes > sizeof(Format)) ? sizeof(Format) : uBytes;
	if(uBytes < 16 || this->Data.Read(Format, uBytes) != uBytes)
	{
		return this->Fail("The file is damaged.");
	}
	const uint uFormat = (Word(Format) == FORMAT_EXTENSIBLE) ? Word(Format + 24) : Word(Format);
	this->uChannels = Word(Format + 2);
	this->uRate = Dword(Format + 4);
	this->uFrameBytes = Word(Format + 12);
	this->uBits = Word(Format + 14);
	this->bFloat = uFormat == FORMAT_FLOAT;
	const bool bBits = this->bFloat ? this->uBits == 32 : this->uBits == 8 || this->uBits == 16 || this->uBits == 24 || this->uBits == 32;
	if((uFormat != FORMAT_PCM && uFormat != FORMAT_FLOAT) || !bBits || this->uChannels == 0 || this->uChannels > MAX_CHANNELS
		|| this->uRate < MIN_RATE || this->uRate > MAX_RATE || this->uFrameBytes != this->uChannels * this->uBits / 8)
	{
		return this->Fail("This kind of WAV file is not supported.");
	}
	return true;
}

static bool HasName(const byte *pIn, const char *sName)
{
	return strncmp((const char *)pIn, sName, 4) == 0;
}

//A WAV file has parts, each with a name and its length.
bool WaveFile::ReadHeader(void)
{
	byte Header[12];
	const ui64 uSize = this->Data.Size();
	if(this->Data.Read(Header, 12) != 12 || !HasName(Header, "RIFF") || !HasName(Header + 8, "WAVE"))
	{
		return this->Fail("This is not a WAV file.");
	}
	ui64 uAt = 12;
	while(this->Data.Seek(uAt) && this->Data.Read(Header, 8) == 8)
	{
		const ui64 uBytes = Dword(Header + 4);
		uAt += 8;
		if(HasName(Header, "fmt ") && !this->ReadFormat((uint)uBytes))
		{
			return false;
		}
		if(HasName(Header, "data"))
		{
			if(!this->uFrameBytes)
			{
				break;
			}
			//The length can be wrong when the file was cut off, or written while it was recorded.
			const ui64 uThere = (uBytes > uSize - uAt) ? uSize - uAt : uBytes;
			this->uStart = uAt;
			this->uFileFrames = (uint)(uThere / this->uFrameBytes);
			const ui64 uPlayed = (ui64)this->uFileFrames * SOUND_RATE / this->uRate;
			if(uPlayed > 0xFFFFFFFFu)
			{
				return this->Fail("The file is too long.");
			}
			this->uFrames = (uint)uPlayed;
			return true;
		}
		uAt += uBytes + (uBytes & 1);
	}
	return this->Fail("The file is damaged.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

short WaveFile::Sample(const byte *pIn) const
{
	if(this->bFloat)
	{
		float fValue;
		memcpy(&fValue, pIn, sizeof(fValue));
		return (short)((fValue >= 1.0f) ? 32767 : (fValue > -1.0f) ? (int)(fValue * 32767.0f) : -32767); //The last also for what is no number.
	}
	if(this->uBits == 8)
	{
		return (short)((pIn[0] - 128) * 256);
	}
	return (short)Word(pIn + this->uBits / 8 - 2); //The two highest bytes.
}

//Reads the buffer from there when the frame is not in it. The last one is also what comes after the end.
bool WaveFile::Frame(uint uFrame, short *pOut)
{
	uFrame = (uFrame >= this->uFileFrames) ? this->uFileFrames - 1 : uFrame;
	if(uFrame < this->uBuffered || uFrame - this->uBuffered >= this->uInBuffer)
	{
		this->uInBuffer = 0;
		if(!this->Data.Seek(this->uStart + (ui64)uFrame * this->uFrameBytes))
		{
			return false;
		}
		const uint uRead = this->Data.Read(this->pBuffer, BUFFER_FRAMES * this->uFrameBytes);
		if(uRead == FILE_ERROR || uRead < this->uFrameBytes)
		{
			return false;
		}
		this->uBuffered = uFrame;
		this->uInBuffer = uRead / this->uFrameBytes;
	}
	//Of more than two channels, these are the front ones.
	const byte *pIn = this->pBuffer + (uFrame - this->uBuffered) * this->uFrameBytes;
	pOut[0] = this->Sample(pIn);
	pOut[1] = (this->uChannels > 1) ? this->Sample(pIn + this->uBits / 8) : pOut[0];
	return true;
}

//With another rate, each frame is somewhere between two of the file.
uint WaveFile::Read(short *pOut, uint uWanted)
{
	uint uRead = 0;
	while(uRead < uWanted && this->uPosition < this->uFrames)
	{
		const ui64 uPlace = (ui64)this->uPosition * this->uRate;
		const uint uFrame = (uint)(uPlace / SOUND_RATE);
		const int iPart = (int)((uPlace % SOUND_RATE) * 256 / SOUND_RATE);
		short First[2];
		short Second[2];
		if(!this->Frame(uFrame, First))
		{
			break;
		}
		Second[0] = First[0];
		Second[1] = First[1];
		if(iPart && !this->Frame(uFrame + 1, Second))
		{
			break;
		}
		pOut[0] = (short)(First[0] + (Second[0] - First[0]) * iPart / 256);
		pOut[1] = (short)(First[1] + (Second[1] - First[1]) * iPart / 256);
		pOut += SOUND_CHANNELS;
		this->uPosition++;
		uRead++;
	}
	return uRead;
}

bool WaveFile::Seek(uint uFrame)
{
	this->uPosition = (uFrame > this->uFrames) ? this->uFrames : uFrame;
	return this->pBuffer != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
