////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPTRANSPORT_CPP_
#define _RDPSERV_RDPTRANSPORT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpTransport.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/sprintf.H"
#include "RdpTransport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TPKT_VERSION		3
#define TPKT_HEADER			4
#define DATA_HEADER			7		//TPKT, and X.224 for data.
#define MCS_DATA			0x68	//Send data indication: from the server.
#define MCS_PRIORITY		0x70

#define X224_REQUEST		0xE0
#define X224_CONFIRM		0xD0
#define NEGOTIATE_REQUEST	1
#define NEGOTIATE_RESPONSE	2
#define NEGOTIATE_FAILURE	3
#define NEGOTIATE_SIZE		8
#define PROTOCOL_TLS		1
#define FAILURE_NEEDS_TLS	1
#define MAX_REQUEST			1024
#define SERVER_REFERENCE	0x1234	//Any number.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpTransport::RdpTransport(void)
{
	this->pBuffer = (byte *)malloc(RDP_MAX_PACKET);
	this->uUsed = 0;
	this->uTaken = 0;
	this->uProtocols = 0;
	this->sError[0] = '\0';
}

RdpTransport::~RdpTransport(void)
{
	free(this->pBuffer);
}

void RdpTransport::Close(void)
{
	this->Connection.Close();
}

bool RdpTransport::Fail(const char *sText)
{
	snprintf(this->sError, sizeof(this->sError), "%s", sText);
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Exactly so many bytes, before the encryption.
bool RdpTransport::ReceiveRaw(byte *pOut, uint uBytes, uint uStarted, uint uTimeout)
{
	uint uDone = 0;
	while(uDone < uBytes)
	{
		const uint uPassed = GetTickCount() - uStarted;
		const uint uGot = (uPassed < uTimeout) ? this->Connection.TcpConnection::Receive(pOut + uDone, uBytes - uDone, uTimeout - uPassed)
			: NET_TIMEOUT;
		if(uGot == 0 || uGot == NET_ERROR || uGot == NET_TIMEOUT)
		{
			return false;
		}
		uDone += uGot;
	}
	return true;
}

//The client says which encryption it knows. The answer is the one that is used from then on.
bool RdpTransport::Open(const TlsCertificate *pCertificate, uint uTimeout)
{
	const uint uStarted = GetTickCount();
	byte Request[MAX_REQUEST];
	if(!this->pBuffer)
	{
		return this->Fail("There is not enough memory.");
	}
	if(!this->ReceiveRaw(Request, TPKT_HEADER, uStarted, uTimeout))
	{
		return false;
	}
	const uint uLength = (Request[2] << 8) | Request[3];
	if(Request[0] != TPKT_VERSION || uLength < DATA_HEADER || uLength > sizeof(Request))
	{
		return this->Fail("It does not speak RDP.");
	}
	if(!this->ReceiveRaw(Request + TPKT_HEADER, uLength - TPKT_HEADER, uStarted, uTimeout))
	{
		return false;
	}
	RdpReader Reader(Request + TPKT_HEADER, uLength - TPKT_HEADER);
	Reader.Skip(1); //Its length.
	if(Reader.Byte() != X224_REQUEST)
	{
		return this->Fail("It does not speak RDP.");
	}
	Reader.Skip(5);

	//Before the question there can be a line for load balancers, "Cookie: mstshash=name".
	uint uKind = Reader.Byte();
	if(uKind > ' ')
	{
		while(Reader.Left() && Reader.Byte() != '\n');
		uKind = Reader.Byte();
	}
	if(uKind == NEGOTIATE_REQUEST) //After it there can be a number for the logs of Windows servers.
	{
		Reader.Skip(3);
		this->uProtocols = Reader.Dword();
	}
	const bool bTls = (this->uProtocols & PROTOCOL_TLS) != 0;

	byte Answer[TPKT_HEADER + 7 + NEGOTIATE_SIZE];
	RdpWriter Writer(Answer, sizeof(Answer));
	Writer.Byte(TPKT_VERSION);
	Writer.Byte(0);
	Writer.BigWord(sizeof(Answer));
	Writer.Byte(sizeof(Answer) - TPKT_HEADER - 1);
	Writer.Byte(X224_CONFIRM);
	Writer.Word(0);
	Writer.Word(SERVER_REFERENCE);
	Writer.Byte(0);
	Writer.Byte(bTls ? NEGOTIATE_RESPONSE : NEGOTIATE_FAILURE);
	Writer.Byte(bTls ? 1 : 0); //More blocks can come from the client, which are not used.
	Writer.Word(NEGOTIATE_SIZE);
	Writer.Dword(bTls ? PROTOCOL_TLS : FAILURE_NEEDS_TLS);
	if(this->Connection.TcpConnection::Send(Answer, sizeof(Answer)) == NET_ERROR)
	{
		return false;
	}
	if(!bTls)
	{
		return this->Fail("The client does not know TLS.");
	}
	const uint uPassed = GetTickCount() - uStarted;
	if(!this->Connection.Accept(pCertificate, (uPassed < uTimeout) ? uTimeout - uPassed : 0))
	{
		return this->Fail(this->Connection.ErrorText());
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The next packet if all of it is there: RDP_NOTHING if not.
uint RdpTransport::Take(RdpReader *pOut, byte *pFirst)
{
	if(this->uTaken)
	{
		this->uUsed -= this->uTaken;
		memmove(this->pBuffer, this->pBuffer + this->uTaken, this->uUsed);
		this->uTaken = 0;
	}
	const byte *pIn = this->pBuffer;
	if(this->uUsed < TPKT_HEADER && !(this->uUsed >= 2 && pIn[0] != TPKT_VERSION && pIn[1] < TPKT_HEADER))
	{
		return RDP_NOTHING;
	}

	const bool bFast = pIn[0] != TPKT_VERSION;
	const uint uHeader = !bFast ? DATA_HEADER : (pIn[1] & 0x80) ? 3 : 2;
	const uint uLength = !bFast ? (pIn[2] << 8) | pIn[3] : (pIn[1] & 0x80) ? ((pIn[1] & 0x7F) << 8) | pIn[2] : pIn[1];
	if(uLength < uHeader || (bFast && (pIn[0] & 3) != 0))
	{
		this->Fail("It sent a packet that is not one of RDP.");
		return RDP_CLOSED;
	}
	if(uLength > this->uUsed)
	{
		return RDP_NOTHING;
	}
	*pFirst = pIn[0];
	pOut->Set(pIn + uHeader, uLength - uHeader);
	this->uTaken = uLength;
	return bFast ? RDP_FAST_PACKET : RDP_PACKET;
}

uint RdpTransport::Receive(RdpReader *pOut, byte *pFirst, uint uTimeout)
{
	const uint uStarted = GetTickCount();
	for(;;)
	{
		const uint uResult = this->Take(pOut, pFirst);
		if(uResult != RDP_NOTHING)
		{
			return uResult;
		}
		const uint uPassed = GetTickCount() - uStarted;
		const uint uGot = this->Connection.Receive(this->pBuffer + this->uUsed, RDP_MAX_PACKET - this->uUsed,
			(uPassed < uTimeout) ? uTimeout - uPassed : 0);
		if(uGot == NET_TIMEOUT)
		{
			return RDP_NOTHING;
		}
		if(uGot == 0 || uGot == NET_ERROR)
		{
			if(uGot == NET_ERROR && !this->Connection.WasCutOff()) //Clients often just go away, that is no error.
			{
				this->Fail(this->Connection.ErrorText());
			}
			return RDP_CLOSED;
		}
		this->uUsed += uGot;
	}
}

bool RdpTransport::Send(const RdpWriter *pPacket)
{
	if(pPacket->Failed())
	{
		return this->Fail("A message was too long.");
	}
	return this->Connection.Send(pPacket->Data(), pPacket->Length()) != NET_ERROR; //If not, the client has gone. That is no error.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpTransport::Begin(RdpWriter *pWriter)
{
	pWriter->Byte(TPKT_VERSION);
	pWriter->Byte(0);
	pWriter->Word(0);		//The length of all, by End().
	pWriter->Byte(2);
	pWriter->Byte(0xF0);	//Data.
	pWriter->Byte(0x80);
}

void RdpTransport::End(RdpWriter *pWriter)
{
	pWriter->SetBigWord(2, pWriter->Length());
}

void RdpTransport::BeginData(RdpWriter *pWriter, uint uChannel)
{
	Begin(pWriter);
	pWriter->Byte(MCS_DATA);
	pWriter->BigWord(RDP_SERVER_USER - 1001);
	pWriter->BigWord(uChannel);
	pWriter->Byte(MCS_PRIORITY);
	pWriter->BigWord(0);	//The length of the rest, by EndData().
}

void RdpTransport::BeginPiece(RdpWriter *pWriter, uint uChannel, uint uTotal, uint uFlags)
{
	BeginData(pWriter, uChannel);
	pWriter->Dword(uTotal);
	pWriter->Dword(uFlags);
}

void RdpTransport::EndData(RdpWriter *pWriter)
{
	const uint uStart = DATA_HEADER + 8;
	pWriter->SetBigWord(uStart - 2, 0x8000 | (pWriter->Length() - uStart));
	End(pWriter);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
