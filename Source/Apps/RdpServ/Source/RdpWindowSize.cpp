////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPWINDOWSIZE_CPP_
#define _RDPSERV_RDPWINDOWSIZE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpWindowSize.h. The names in quotes are those of the documents MS-RDPEDYC and MS-RDPEDISP.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "RdpHandshake.h"
#include "RdpWindowSize.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Messages of the outer channel: the high four bits of the first byte. The low two say how long the number of the channel is.
#define DYNAMIC_CREATE		1
#define DYNAMIC_DATA		3
#define DYNAMIC_CLOSE		4
#define DYNAMIC_VERSION		5		//"Capabilities"

#define SIZE_CHANNEL		"Microsoft::Windows::RDS::DisplayControl"
#define SIZE_CHANNEL_ID		1

//And those in the channel of the sizes.
#define SIZE_LAYOUT			2		//"Monitor Layout"
#define SIZE_LIMITS			5		//"Caps"
#define LAYOUT_PRIMARY		0x01
#define LAYOUT_BYTES		40		//Of each monitor.
#define MAX_MONITORS		16

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpWindowSize::RdpWindowSize(RdpTransport *pNewTransport)
{
	this->pTransport = pNewTransport;
	this->uChannel = 0;
	this->bShow = false;
	this->bAsked = false;
	this->bOpen = false;
	this->uWidth = 0;
	this->uHeight = 0;
}

void RdpWindowSize::TakeSize(uint *pWidth, uint *pHeight)
{
	*pWidth = this->uWidth;
	*pHeight = this->uHeight;
	this->uWidth = 0;
	this->uHeight = 0;
}

bool RdpWindowSize::Send(const RdpWriter *pMessage)
{
	byte Packet[128];
	RdpWriter Writer(Packet, sizeof(Packet));
	RdpTransport::BeginPiece(&Writer, this->uChannel, pMessage->Length(), PIECE_FIRST | PIECE_LAST | (this->bShow ? PIECE_SHOW : 0));
	Writer.Bytes(pMessage->Data(), pMessage->Length());
	RdpTransport::EndData(&Writer);
	return this->pTransport->Send(&Writer);
}

bool RdpWindowSize::Start(uint uNewChannel, bool bNewShow)
{
	byte Message[8];
	RdpWriter Writer(Message, sizeof(Message));
	this->uChannel = uNewChannel;
	this->bShow = bNewShow;
	Writer.Byte(DYNAMIC_VERSION << 4);
	Writer.Byte(0);
	Writer.Word(1);
	return this->Send(&Writer);
}

bool RdpWindowSize::OpenChannel(void)
{
	byte Message[64];
	RdpWriter Writer(Message, sizeof(Message));
	this->bAsked = true;
	Writer.Byte(DYNAMIC_CREATE << 4);
	Writer.Byte(SIZE_CHANNEL_ID);
	Writer.Text(SIZE_CHANNEL);
	Writer.Byte(0);
	return this->Send(&Writer);
}

//One monitor, of the largest size that this server takes.
bool RdpWindowSize::SendLimits(void)
{
	byte Message[32];
	RdpWriter Writer(Message, sizeof(Message));
	this->bOpen = true;
	Writer.Byte(DYNAMIC_DATA << 4);
	Writer.Byte(SIZE_CHANNEL_ID);
	Writer.Dword(SIZE_LIMITS);
	Writer.Dword(20);
	Writer.Dword(1);
	Writer.Dword(RDP_MAX_WIDTH);
	Writer.Dword(RDP_MAX_HEIGHT);
	return this->Send(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpWindowSize::Receive(RdpReader *pIn)
{
	pIn->Skip(4);
	const uint uFlags = pIn->Dword();
	if(!this->uChannel || (uFlags & (PIECE_FIRST | PIECE_LAST | PIECE_COMPRESSED)) != (PIECE_FIRST | PIECE_LAST))
	{
		return true; //No message that is used here is that long.
	}
	const uint uFirst = pIn->Byte();
	const uint uKind = uFirst >> 4;
	if(uKind == DYNAMIC_VERSION)
	{
		return this->bAsked || pIn->Failed() || this->OpenChannel();
	}
	const uint uIdBytes = uFirst & 3;
	const uint uId = (uIdBytes == 0) ? pIn->Byte() : (uIdBytes == 1) ? pIn->Word() : pIn->Dword();
	if(pIn->Failed() || uId != SIZE_CHANNEL_ID || !this->bAsked)
	{
		return true;
	}
	if(uKind == DYNAMIC_CREATE && !this->bOpen)
	{
		const int iStatus = (int)pIn->Dword();
		return pIn->Failed() || iStatus < 0 || this->SendLimits(); //A client that does not know the channel refuses it.
	}
	if(uKind == DYNAMIC_CLOSE)
	{
		this->bOpen = false;
	}
	else if(uKind == DYNAMIC_DATA && this->bOpen)
	{
		this->ReadLayout(pIn);
	}
	return true;
}

static uint Limit(uint uValue, uint uHighest)
{
	return (uValue < RDP_MIN_SIZE) ? RDP_MIN_SIZE : (uValue > uHighest) ? uHighest : uValue;
}

//The size of the primary monitor, which is the window if the client does not use all of a screen.
void RdpWindowSize::ReadLayout(RdpReader *pIn)
{
	const uint uType = pIn->Dword();
	pIn->Skip(4);
	const uint uBytes = pIn->Dword();
	const uint uCount = pIn->Dword();
	if(uType != SIZE_LAYOUT || uBytes < LAYOUT_BYTES || uCount == 0 || uCount > MAX_MONITORS)
	{
		return;
	}
	for(uint uMonitor = 0; uMonitor < uCount; uMonitor++)
	{
		RdpReader Monitor = pIn->Part(uBytes);
		const uint uFlags = Monitor.Dword();
		Monitor.Skip(8);
		const uint uNewWidth = Monitor.Dword();
		const uint uNewHeight = Monitor.Dword();
		if(pIn->Failed() || uNewWidth == 0 || uNewHeight == 0)
		{
			return;
		}
		if(uMonitor == 0 || (uFlags & LAYOUT_PRIMARY))
		{
			this->uWidth = Limit(uNewWidth, RDP_MAX_WIDTH);
			this->uHeight = Limit(uNewHeight, RDP_MAX_HEIGHT);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
