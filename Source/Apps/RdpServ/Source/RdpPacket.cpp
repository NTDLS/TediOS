////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPPACKET_CPP_
#define _RDPSERV_RDPPACKET_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpPacket.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RdpPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpReader::Set(const byte *pNewIn, uint uBytes)
{
	this->pIn = pNewIn;
	this->uAt = 0;
	this->uEnd = uBytes;
	this->bFailed = false;
}

const byte *RdpReader::Bytes(uint uBytes)
{
	if(uBytes > this->Left())
	{
		this->uAt = this->uEnd;
		this->bFailed = true;
		return NULL;
	}
	const byte *pBytes = this->pIn + this->uAt;
	this->uAt += uBytes;
	return pBytes;
}

uint RdpReader::Byte(void)
{
	const byte *pBytes = this->Bytes(1);
	return pBytes ? pBytes[0] : 0;
}

uint RdpReader::Word(void)
{
	const byte *pBytes = this->Bytes(2);
	return pBytes ? pBytes[0] | (pBytes[1] << 8) : 0;
}

uint RdpReader::Dword(void)
{
	const uint uLow = this->Word();
	return uLow | (this->Word() << 16);
}

ui64 RdpReader::Long(void)
{
	const ui64 uLow = this->Dword();
	return uLow | ((ui64)this->Dword() << 32);
}

uint RdpReader::BigWord(void)
{
	const byte *pBytes = this->Bytes(2);
	return pBytes ? (pBytes[0] << 8) | pBytes[1] : 0;
}

RdpReader RdpReader::Part(uint uBytes)
{
	const byte *pBytes = this->Bytes(uBytes);
	return pBytes ? RdpReader(pBytes, uBytes) : RdpReader();
}

uint RdpReader::PackedLength(void)
{
	const uint uFirst = this->Byte();
	return (uFirst & 0x80) ? ((uFirst & 0x7F) << 8) | this->Byte() : uFirst;
}

//A tag above 0xFF has two bytes. The length is one byte, or 0x81 or 0x82 and then so many bytes with it.
uint RdpReader::TagLength(uint uTag)
{
	const uint uFound = (uTag > 0xFF) ? this->BigWord() : this->Byte();
	const uint uLength = this->Byte();
	if(uFound != uTag || uLength > 0x82 || uLength == 0x80)
	{
		this->bFailed = true;
		return 0;
	}
	return (uLength == 0x82) ? this->BigWord() : (uLength == 0x81) ? this->Byte() : uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpWriter::RdpWriter(byte *pNewOut, uint uNewSize)
{
	this->pOut = pNewOut;
	this->uUsed = 0;
	this->uSize = uNewSize;
	this->bFailed = false;
}

void RdpWriter::Bytes(const void *pIn, uint uBytes)
{
	if(uBytes > this->uSize - this->uUsed)
	{
		this->bFailed = true;
		return;
	}
	memcpy(this->pOut + this->uUsed, pIn, uBytes);
	this->uUsed += uBytes;
}

void RdpWriter::Skip(uint uBytes)
{
	this->bFailed = this->bFailed || uBytes > this->uSize - this->uUsed;
	this->uUsed += this->bFailed ? 0 : uBytes;
}

void RdpWriter::Zeros(uint uBytes)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		this->Byte(0);
	}
}

void RdpWriter::Byte(uint uValue)
{
	const byte uByte = (byte)uValue;
	this->Bytes(&uByte, 1);
}

void RdpWriter::Word(uint uValue)
{
	this->Byte(uValue);
	this->Byte(uValue >> 8);
}

void RdpWriter::Dword(uint uValue)
{
	this->Word(uValue);
	this->Word(uValue >> 16);
}

void RdpWriter::Long(ui64 uValue)
{
	this->Dword((uint)uValue);
	this->Dword((uint)(uValue >> 32));
}

void RdpWriter::BigWord(uint uValue)
{
	this->Byte(uValue >> 8);
	this->Byte(uValue);
}

void RdpWriter::SetWord(uint uAt, uint uValue)
{
	this->SetBigWord(uAt, ((uValue & 0xFF) << 8) | ((uValue >> 8) & 0xFF));
}

void RdpWriter::SetBigWord(uint uAt, uint uValue)
{
	if(uAt + 2 > this->uUsed)
	{
		this->bFailed = true;
		return;
	}
	this->pOut[uAt] = (byte)(uValue >> 8);
	this->pOut[uAt + 1] = (byte)uValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
