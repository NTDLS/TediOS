////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PACKETS_PACKETCONNECTION_CPP_
#define _PACKETS_PACKETCONNECTION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PacketConnection.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "PacketConnection.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PacketConnection::PacketConnection(void)
{
	this->uMaxSize = PACKET_MAX_SIZE;
	this->bTimedOut = false;
}

PacketConnection::~PacketConnection(void)
{
}

bool PacketConnection::Connect(uint uIp, uint uPort, uint uTimeout)
{
	return this->Tcp.Connect(uIp, uPort, uTimeout);
}

bool PacketConnection::Send(Packet *pPacket)
{
	if(pPacket->Failed() || !pPacket->Grow(0))
	{
		return false; //It is not whole: it ran out of memory while it was written.
	}
	//The header goes in front of the data, so that it is one Send() and usually one segment.
	byte *pHeader = pPacket->Buffer();
	const uint uSize = pPacket->uSize;
	const ushort uFlags = 0;
	memcpy(pHeader, &uSize, 4);
	memcpy(pHeader + 4, &pPacket->uType, 2);
	memcpy(pHeader + 6, &uFlags, 2);
	memcpy(pHeader + 8, &pPacket->uId, 4);
	const uint uTotal = PACKET_HEADER_SIZE + uSize;
	return this->Tcp.Send(pHeader, uTotal) == uTotal;
}

bool PacketConnection::Receive(Packet *pPacket, uint uTimeout)
{
	this->bTimedOut = false;
	byte Header[PACKET_HEADER_SIZE];
	const uint uGot = this->Tcp.Receive(Header, PACKET_HEADER_SIZE, uTimeout);
	if(uGot == NET_TIMEOUT)
	{
		this->bTimedOut = true;
		return false;
	}
	if(uGot == 0 || uGot == NET_ERROR)
	{
		this->Tcp.Close();
		return false;
	}
	if(uGot < PACKET_HEADER_SIZE && !this->Tcp.ReceiveExact(Header + uGot, PACKET_HEADER_SIZE - uGot, PACKET_DATA_TIMEOUT))
	{
		this->Tcp.Close();
		return false;
	}

	uint uSize;
	ushort uType;
	uint uId;
	memcpy(&uSize, Header, 4);
	memcpy(&uType, Header + 4, 2);
	memcpy(&uId, Header + 8, 4);
	pPacket->Reset(uType, uId);
	if(uSize > this->uMaxSize || !pPacket->SetSize(uSize))
	{
		this->Tcp.Close();
		return false;
	}
	if(uSize && !this->Tcp.ReceiveExact(pPacket->Buffer() + PACKET_HEADER_SIZE, uSize, PACKET_DATA_TIMEOUT))
	{
		this->Tcp.Close();
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
