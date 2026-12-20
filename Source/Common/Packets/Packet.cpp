////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PACKETS_PACKET_CPP_
#define _PACKETS_PACKET_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Packet.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "Packet.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Packet::Packet(void)
{
	this->pBuffer = NULL;
	this->uCapacity = 0;
	this->Reset(0, 0);
}

Packet::Packet(ushort uType, uint uId)
{
	this->pBuffer = NULL;
	this->uCapacity = 0;
	this->Reset(uType, uId);
}

Packet::~Packet(void)
{
	free(this->pBuffer);
}

void Packet::Reset(ushort uType, uint uId)
{
	this->uType = uType;
	this->uId = uId;
	this->uSize = 0;
	this->uRead = 0;
	this->bFailed = false;
}

bool Packet::Grow(uint uBytes)
{
	if(uBytes > PACKET_MAX_SIZE * 64 || this->uSize + uBytes < this->uSize)
	{
		this->bFailed = true;
		return false;
	}
	if(this->pBuffer && this->uSize + uBytes <= this->uCapacity)
	{
		return true;
	}
	uint uNew = this->uCapacity ? this->uCapacity : 256;
	while(uNew < this->uSize + uBytes)
	{
		uNew *= 2;
	}
	byte *pNew = (byte *)realloc(this->pBuffer, PACKET_HEADER_SIZE + uNew);
	if(!pNew)
	{
		this->bFailed = true;
		return false;
	}
	this->pBuffer = pNew;
	this->uCapacity = uNew;
	return true;
}

bool Packet::SetSize(uint uBytes)
{
	this->uSize = 0;
	this->uRead = 0;
	this->bFailed = false;
	if(!this->Grow(uBytes))
	{
		return false;
	}
	this->uSize = uBytes;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

byte *Packet::Reserve(uint uBytes)
{
	if(!this->Grow(uBytes))
	{
		return NULL;
	}
	byte *pAt = this->pBuffer + PACKET_HEADER_SIZE + this->uSize;
	this->uSize += uBytes;
	return pAt;
}

bool Packet::PutBytes(const void *pData, uint uBytes)
{
	byte *pAt = this->Reserve(uBytes);
	if(!pAt)
	{
		return false;
	}
	if(uBytes)
	{
		memcpy(pAt, pData, uBytes);
	}
	return true;
}

bool Packet::PutByte(byte uValue)
{
	return this->PutBytes(&uValue, 1);
}

bool Packet::PutUShort(ushort uValue)
{
	return this->PutBytes(&uValue, 2); //x86 is little-endian already.
}

bool Packet::PutUInt(uint uValue)
{
	return this->PutBytes(&uValue, 4);
}

bool Packet::PutUInt64(ui64 uValue)
{
	return this->PutBytes(&uValue, 8);
}

bool Packet::PutString(const char *sText)
{
	sText = sText ? sText : "";
	const uint uLength = strlen(sText);
	return this->PutUInt(uLength) && this->PutBytes(sText, uLength);
}

bool Packet::PutBlock(const void *pData, uint uBytes)
{
	return this->PutUInt(uBytes) && this->PutBytes(pData, uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Packet::GetBytes(void *pOut, uint uBytes)
{
	if(this->bFailed || uBytes > this->uSize - this->uRead)
	{
		this->bFailed = true;
		memset(pOut, 0, uBytes);
		return false;
	}
	if(uBytes)
	{
		memcpy(pOut, this->pBuffer + PACKET_HEADER_SIZE + this->uRead, uBytes);
	}
	this->uRead += uBytes;
	return true;
}

byte Packet::GetByte(void)
{
	byte uValue;
	this->GetBytes(&uValue, 1);
	return uValue;
}

ushort Packet::GetUShort(void)
{
	ushort uValue;
	this->GetBytes(&uValue, 2);
	return uValue;
}

uint Packet::GetUInt(void)
{
	uint uValue;
	this->GetBytes(&uValue, 4);
	return uValue;
}

bool Packet::GetString(char *sOut, uint uMaxSize)
{
	sOut[0] = '\0';
	const uint uLength = this->GetUInt();
	if(this->bFailed || uLength >= uMaxSize || uLength > this->uSize - this->uRead)
	{
		this->bFailed = true;
		return false;
	}
	this->GetBytes(sOut, uLength);
	sOut[uLength] = '\0';
	return true;
}

const byte *Packet::GetBlock(uint *uBytes)
{
	*uBytes = this->GetUInt();
	if(this->bFailed || *uBytes > this->uSize - this->uRead)
	{
		this->bFailed = true;
		*uBytes = 0;
		return NULL;
	}
	const byte *pAt = this->pBuffer + PACKET_HEADER_SIZE + this->uRead;
	this->uRead += *uBytes;
	return pAt;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
