////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPCHANNEL_CPP_
#define _RDPSERV_RDPCHANNEL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpChannel.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "RdpChannel.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PIECE_BYTES			1600
#define PIECE_ROOM			(PIECE_BYTES + 64)	//With all headers.
#define PACKET_BYTES		(32 * PIECE_ROOM)
#define PACKETS_AT_ONCE		4
#define FIRST_ROOM			4096

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpChannel::RdpChannel(RdpTransport *pNewTransport, uint uNewLimit)
{
	this->pTransport = pNewTransport;
	this->uChannel = 0;
	this->bShow = false;
	this->pPacket = NULL;
	this->pFirst = NULL;
	this->pLast = NULL;
	this->uSent = 0;
	this->uWaiting = 0;
	this->pIncoming = NULL;
	this->uIncoming = 0;
	this->uRoom = 0;
	this->uLimit = uNewLimit;
	this->bSkip = true;
}

RdpChannel::~RdpChannel(void)
{
	while(this->pFirst)
	{
		MESSAGE *pMessage = this->pFirst;
		this->pFirst = pMessage->pNext;
		free(pMessage->pData);
		free(pMessage);
	}
	free(this->pIncoming);
	free(this->pPacket);
}

bool RdpChannel::Open(uint uNewChannel, bool bNewShow)
{
	this->uChannel = uNewChannel;
	this->bShow = bNewShow;
	this->pPacket = (byte *)malloc(PACKET_BYTES);
	return this->pPacket != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpChannel::Add(const RdpWriter *pMessage)
{
	byte *pCopy = pMessage->Failed() ? NULL : (byte *)malloc(pMessage->Length());
	if(!pCopy)
	{
		return false;
	}
	memcpy(pCopy, pMessage->Data(), pMessage->Length());
	return this->AddOwn(pCopy, pMessage->Length());
}

bool RdpChannel::AddOwn(byte *pMessage, uint uBytes)
{
	MESSAGE *pNew = (MESSAGE *)malloc(sizeof(MESSAGE));
	if(!pNew || !uBytes)
	{
		free(pNew);
		free(pMessage);
		return false;
	}
	pNew->pNext = NULL;
	pNew->pData = pMessage;
	pNew->uBytes = uBytes;
	if(this->pFirst)
	{
		this->pLast->pNext = pNew;
	}
	else{
		this->pFirst = pNew;
	}
	this->pLast = pNew;
	this->uWaiting += uBytes;
	return true;
}

bool RdpChannel::Update(void)
{
	for(uint uPacket = 0; uPacket < PACKETS_AT_ONCE && this->pFirst; uPacket++)
	{
		RdpWriter Writer(this->pPacket, PACKET_BYTES);
		while(this->pFirst && Writer.Length() + PIECE_ROOM <= PACKET_BYTES)
		{
			MESSAGE *pMessage = this->pFirst;
			const uint uLeft = pMessage->uBytes - this->uSent;
			const uint uPiece = (uLeft < PIECE_BYTES) ? uLeft : PIECE_BYTES;
			RdpWriter Piece(this->pPacket + Writer.Length(), PACKET_BYTES - Writer.Length());
			RdpTransport::BeginPiece(&Piece, this->uChannel, pMessage->uBytes, (this->uSent ? 0 : PIECE_FIRST) | ((uPiece == uLeft) ? PIECE_LAST : 0)
				| (this->bShow ? PIECE_SHOW : 0));
			Piece.Bytes(pMessage->pData + this->uSent, uPiece);
			RdpTransport::EndData(&Piece);
			Writer.Skip(Piece.Length());
			this->uSent += uPiece;
			this->uWaiting -= uPiece;
			if(uPiece == uLeft)
			{
				this->pFirst = pMessage->pNext;
				this->uSent = 0;
				free(pMessage->pData);
				free(pMessage);
			}
		}
		if(!this->pTransport->Send(&Writer))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpChannel::Receive(RdpReader *pIn, RdpReader *pMessage)
{
	const uint uTotal = pIn->Dword();
	const uint uFlags = pIn->Dword();
	if(!this->pPacket || pIn->Failed())
	{
		return false;
	}
	if(uFlags & PIECE_FIRST)
	{
		this->uIncoming = 0;
		this->bSkip = false;
	}
	const uint uBytes = pIn->Left();
	if((uFlags & PIECE_COMPRESSED) || uTotal > this->uLimit || uBytes > this->uLimit - this->uIncoming)
	{
		this->bSkip = true;
	}
	if(!this->bSkip && this->uIncoming + uBytes > this->uRoom)
	{
		uint uNew = this->uRoom ? this->uRoom : FIRST_ROOM;
		while(uNew < this->uIncoming + uBytes)
		{
			uNew *= 2;
		}
		byte *pNew = (byte *)realloc(this->pIncoming, uNew);
		this->bSkip = !pNew;
		if(pNew)
		{
			this->pIncoming = pNew;
			this->uRoom = uNew;
		}
	}
	if(this->bSkip)
	{
		return false;
	}
	memcpy(this->pIncoming + this->uIncoming, pIn->Bytes(uBytes), uBytes);
	this->uIncoming += uBytes;
	if(!(uFlags & PIECE_LAST))
	{
		return false;
	}
	this->bSkip = true; //Until the next first piece.
	pMessage->Set(this->pIncoming, this->uIncoming);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
