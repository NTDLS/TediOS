////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SSHPACKET_CPP_
#define _SSH_SSHPACKET_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SshPacket.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API/Heap.h"
#include "SshPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SshWriter::SshWriter(byte *pMemory, uint uSize)
{
	this->pData = pMemory;
	this->uSize = uSize;
	this->uUsed = 0;
	this->bFull = false;
}

void SshWriter::Start(byte uMessage)
{
	this->uUsed = 0;
	this->bFull = false;
	this->Byte(uMessage);
}

void SshWriter::Byte(byte uValue)
{
	this->Bytes(&uValue, 1);
}

void SshWriter::Number(uint uValue)
{
	const byte Value[4] = { (byte)(uValue >> 24), (byte)(uValue >> 16), (byte)(uValue >> 8), (byte)uValue };
	this->Bytes(Value, sizeof(Value));
}

void SshWriter::Long(ui64 uValue)
{
	this->Number((uint)(uValue >> 32));
	this->Number((uint)uValue);
}

void SshWriter::Bytes(const void *pIn, uint uBytes)
{
	if(uBytes > this->uSize - this->uUsed)
	{
		this->bFull = true;
		return;
	}
	memcpy(this->pData + this->uUsed, pIn, uBytes);
	this->uUsed += uBytes;
}

void SshWriter::String(const void *pIn, uint uBytes)
{
	this->Number(uBytes);
	this->Bytes(pIn, uBytes);
}

void SshWriter::Text(const char *sText)
{
	this->String(sText, strlen(sText));
}

//Without zeros at the start, but with one if the highest bit is set: else it would be a negative number.
void SshWriter::BigNumber(const byte *pIn, uint uBytes)
{
	while(uBytes && !*pIn)
	{
		pIn++;
		uBytes--;
	}
	const bool bZero = uBytes && (*pIn & 0x80);
	this->Number(uBytes + (bZero ? 1 : 0));
	if(bZero)
	{
		this->Byte(0);
	}
	this->Bytes(pIn, uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SshReader::Set(const byte *pIn, uint uBytes)
{
	this->pData = pIn;
	this->uLeft = uBytes;
	this->bBad = false;
}

const byte *SshReader::Bytes(uint uBytes)
{
	if(uBytes > this->uLeft)
	{
		this->bBad = true;
		this->uLeft = 0;
		return NULL;
	}
	const byte *pBytes = this->pData;
	this->pData += uBytes;
	this->uLeft -= uBytes;
	return pBytes;
}

byte SshReader::Byte(void)
{
	const byte *pByte = this->Bytes(1);
	return pByte ? *pByte : 0;
}

uint SshReader::Number(void)
{
	const byte *pIn = this->Bytes(4);
	return pIn ? ((uint)pIn[0] << 24) | (pIn[1] << 16) | (pIn[2] << 8) | pIn[3] : 0;
}

ui64 SshReader::Long(void)
{
	const ui64 uHigh = this->Number();
	return (uHigh << 32) | this->Number();
}

const byte *SshReader::String(uint *pBytes)
{
	const uint uBytes = this->Number();
	const byte *pString = this->Bytes(uBytes);
	*pBytes = pString ? uBytes : 0;
	return pString ? pString : (const byte *)"";
}

bool SshReader::Text(char *sOut, uint uMaxSize)
{
	uint uBytes;
	const byte *pText = this->String(&uBytes);
	const uint uCopy = (uBytes < uMaxSize) ? uBytes : uMaxSize - 1;
	memcpy(sOut, pText, uCopy);
	sOut[uCopy] = '\0';
	return !this->bBad && strlen(sOut) == uBytes;
}

char *SshReader::TakeText(void)
{
	uint uBytes;
	const byte *pText = this->String(&uBytes);
	char *sOut = this->bBad ? NULL : (char *)malloc(uBytes + 1);
	if(sOut)
	{
		memcpy(sOut, pText, uBytes);
		sOut[uBytes] = '\0';
		if(strlen(sOut) != uBytes)
		{
			free(sOut);
			sOut = NULL;
		}
	}
	return sOut;
}

bool SshReader::Is(const char *sText)
{
	uint uBytes;
	const byte *pText = this->String(&uBytes);
	return uBytes == strlen(sText) && memcmp((void *)pText, (void *)sText, uBytes) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
