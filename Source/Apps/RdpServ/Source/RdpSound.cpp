////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPSOUND_CPP_
#define _RDPSERV_RDPSOUND_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpSound.h. The names in quotes are those of the document MS-RDPEA.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "RdpServer.h"
#include "RdpSound.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The messages, "SNDPROLOG".
#define SOUND_CONFIRM			0x05	//"Wave Confirm"
#define SOUND_TRAINING			0x06
#define SOUND_FORMATS			0x07
#define SOUND_WAVE				0x0D	//"Wave2"

#define SOUND_VERSION			8		//Of the channel. A client with an older one does not know SOUND_WAVE.
#define FORMAT_PCM				1
#define SAMPLE_BITS				16

#define WAVE_HEADER				16
#define PIECE_BYTES				1600	//Of a message, more is not allowed in one packet.
#define BLOCK_FRAMES			SOUND_FRAMES(20)	//When a block is sent. The largest one has twice that.
#define START_FRAMES			SOUND_FRAMES(60)	//The silence at the start.
#define QUIET_FRAMES			SOUND_FRAMES(1000)	//After that much silence, nothing is sent until there is a sound.
#define MOST_QUEUED				SOUND_FRAMES(500)	//Then the client is behind, until it has only:
#define LEAST_QUEUED			SOUND_FRAMES(150)
#define CONFIRM_TIME			3000	//Milliseconds. A client that says nothing for that long has lost the blocks.
#define ROOM_FRAMES				(START_FRAMES + 2 * BLOCK_FRAMES)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpSound::RdpSound(RdpTransport *pNewTransport)
{
	this->pTransport = pNewTransport;
	this->uChannel = 0;
	this->bShow = false;
	this->uMessage = 0;
	this->bTooLong = false;
	this->bFormat = false;
	this->uFormat = 0;
	this->bReady = false;
	this->bListening = false;
	this->pOut = NULL;
	this->pBlock = NULL;
	this->uInBlock = 0;
	this->uSilence = QUIET_FRAMES;
	this->uBlock = 0;
	this->uFirstBlock = 0;
	this->uQueued = 0;
	this->uConfirmedAt = 0;
	this->uPlaysUntil = 0;
	this->uRest = 0;
	this->bBehind = false;
}

RdpSound::~RdpSound(void)
{
	free(this->pOut);
	free(this->pBlock);
}

//In as many pieces as it needs.
bool RdpSound::Send(const RdpWriter *pMessage)
{
	const uint uTotal = pMessage->Length();
	for(uint uAt = 0; uAt < uTotal; uAt += PIECE_BYTES)
	{
		byte Packet[PIECE_BYTES + 64];
		RdpWriter Writer(Packet, sizeof(Packet));
		const uint uBytes = (uTotal - uAt > PIECE_BYTES) ? PIECE_BYTES : uTotal - uAt;
		RdpTransport::BeginPiece(&Writer, this->uChannel, uTotal,
			((uAt == 0) ? PIECE_FIRST : 0) | ((uAt + uBytes == uTotal) ? PIECE_LAST : 0) | (this->bShow ? PIECE_SHOW : 0));
		Writer.Bytes(pMessage->Data() + uAt, uBytes);
		RdpTransport::EndData(&Writer);
		if(!this->pTransport->Send(&Writer))
		{
			return false;
		}
	}
	return true;
}

//Tells the client the one format that there is.
bool RdpSound::Start(uint uNewChannel, bool bNewShow)
{
	this->uChannel = uNewChannel;
	this->bShow = bNewShow;
	this->pBlock = (short *)malloc(ROOM_FRAMES * SOUND_FRAME_BYTES);
	this->pOut = (byte *)malloc(WAVE_HEADER + ROOM_FRAMES * SOUND_FRAME_BYTES);
	if(!this->pBlock || !this->pOut)
	{
		return false;
	}
	byte Out[64];
	RdpWriter Writer(Out, sizeof(Out));
	Writer.Byte(SOUND_FORMATS);
	Writer.Byte(0);
	Writer.Word(20 + 18);
	Writer.Zeros(14);			//Only the client uses these.
	Writer.Word(1);
	Writer.Byte(0xFF);			//The number before the first block.
	Writer.Word(SOUND_VERSION);
	Writer.Byte(0);

	Writer.Word(FORMAT_PCM);
	Writer.Word(SOUND_CHANNELS);
	Writer.Dword(SOUND_RATE);
	Writer.Dword(SOUND_RATE * SOUND_FRAME_BYTES);
	Writer.Word(SOUND_FRAME_BYTES);
	Writer.Word(SAMPLE_BITS);
	Writer.Word(0);
	return this->Send(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpSound::Receive(RdpReader *pIn)
{
	pIn->Skip(4);
	const uint uFlags = pIn->Dword();
	if(!this->pOut || pIn->Failed())
	{
		return true;
	}
	if(uFlags & PIECE_FIRST)
	{
		this->uMessage = 0;
		this->bTooLong = false;
	}
	const uint uBytes = pIn->Left();
	if((uFlags & PIECE_COMPRESSED) || uBytes > SOUND_MESSAGE - this->uMessage)
	{
		this->bTooLong = true;
	}
	if(!this->bTooLong)
	{
		memcpy(this->Message + this->uMessage, pIn->Bytes(uBytes), uBytes);
		this->uMessage += uBytes;
	}
	return !(uFlags & PIECE_LAST) || this->bTooLong || this->HandleMessage();
}

bool RdpSound::HandleMessage(void)
{
	RdpReader Reader(this->Message, this->uMessage);
	const uint uType = Reader.Byte();
	Reader.Skip(3);
	switch(uType)
	{
		case SOUND_FORMATS:
			this->ReadFormats(&Reader);
			return !this->bFormat || this->SendTraining();
		case SOUND_TRAINING:
			this->bReady = this->bFormat;
			break;
		case SOUND_CONFIRM:
			Reader.Skip(2);
			this->Confirm(Reader.Byte());
			break;
	}
	return true;
}

//Those of TediOS that the client can play. Its numbers of them count.
void RdpSound::ReadFormats(RdpReader *pIn)
{
	pIn->Skip(14);
	const uint uCount = pIn->Word();
	pIn->Skip(1);
	const uint uVersion = pIn->Word();
	pIn->Skip(1);
	this->bFormat = false;
	for(uint uNumber = 0; uNumber < uCount && !pIn->Failed(); uNumber++)
	{
		const uint uKind = pIn->Word();
		const uint uChannels = pIn->Word();
		const uint uRate = pIn->Dword();
		pIn->Skip(6);
		const uint uBits = pIn->Word();
		pIn->Skip(pIn->Word());
		if(!pIn->Failed() && uKind == FORMAT_PCM && uChannels == SOUND_CHANNELS && uRate == SOUND_RATE && uBits == SAMPLE_BITS)
		{
			this->bFormat = uVersion >= SOUND_VERSION;
			this->uFormat = uNumber;
			return;
		}
	}
}

//The client has to answer this before anything is played.
bool RdpSound::SendTraining(void)
{
	byte Out[8];
	RdpWriter Writer(Out, sizeof(Out));
	Writer.Byte(SOUND_TRAINING);
	Writer.Byte(0);
	Writer.Word(4);
	Writer.Word(GetTickCount() & 0xFFFF);
	Writer.Word(0);
	return this->Send(&Writer);
}

//It has this block, and so those before it. That does not say that they were played: the client of Windows confirms them at once.
void RdpSound::Confirm(uint uNumber)
{
	const uint uWaiting = (this->uBlock - this->uFirstBlock) % SOUND_BLOCKS;
	const uint uDone = (uNumber + 1 - this->uFirstBlock) % SOUND_BLOCKS;
	if(uDone > uWaiting)
	{
		return; //It never got that one, or it said this before.
	}
	for(uint uCount = 0; uCount < uDone; uCount++)
	{
		this->uQueued -= this->uLengths[this->uFirstBlock];
		this->uFirstBlock = (this->uFirstBlock + 1) % SOUND_BLOCKS;
	}
	this->uConfirmedAt = GetTickCount();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What is in the block from there on.
bool RdpSound::IsSilent(uint uFrom) const
{
	for(uint uSample = uFrom * SOUND_CHANNELS; uSample < this->uInBlock * SOUND_CHANNELS; uSample++)
	{
		if(this->pBlock[uSample])
		{
			return false;
		}
	}
	return true;
}

bool RdpSound::Update(RdpServer *pServer, const RdpSession *pSession)
{
	if(!this->bReady)
	{
		return true;
	}
	if(!this->bListening)
	{
		pServer->StartSound(pSession);
		this->bListening = true;
	}
	for(;;)
	{
		const uint uGot = pServer->ReadSound(pSession, this->pBlock + this->uInBlock * SOUND_CHANNELS, BLOCK_FRAMES);
		const uint uBefore = this->uInBlock;
		this->uInBlock += uGot;
		if(this->IsSilent(uBefore))
		{
			this->uSilence = (this->uSilence + uGot > QUIET_FRAMES) ? QUIET_FRAMES : this->uSilence + uGot;
			if(this->uSilence == QUIET_FRAMES)
			{
				this->uInBlock = 0;
				if(!uGot)
				{
					return true;
				}
				continue;
			}
		}
		else{
			this->uSilence = 0;
		}
		if(this->uInBlock < BLOCK_FRAMES)
		{
			return true;
		}
		if(!this->SendBlock())
		{
			return false;
		}
	}
}

bool RdpSound::SendBlock(void)
{
	if(this->uQueued && GetTickCount() - this->uConfirmedAt > CONFIRM_TIME)
	{
		this->uFirstBlock = this->uBlock;
		this->uQueued = 0;
	}
	this->bBehind = this->uQueued > (this->bBehind ? LEAST_QUEUED : MOST_QUEUED);
	if(this->bBehind)
	{
		this->uInBlock = 0;
		return true;
	}
	const uint uNow = GetTickCount();
	if((int)(this->uPlaysUntil - uNow) <= 0)
	{
		//It has nothing to play any more: a new start.
		this->uPlaysUntil = uNow;
		this->uRest = 0;
		memmove(this->pBlock + START_FRAMES * SOUND_CHANNELS, this->pBlock, this->uInBlock * SOUND_FRAME_BYTES);
		memset(this->pBlock, 0, START_FRAMES * SOUND_FRAME_BYTES);
		this->uInBlock += START_FRAMES;
	}
	if(!this->uQueued)
	{
		this->uConfirmedAt = uNow;
	}
	this->uRest += this->uInBlock * 1000;
	this->uPlaysUntil += this->uRest / SOUND_RATE;
	this->uRest %= SOUND_RATE;
	const uint uBytes = this->uInBlock * SOUND_FRAME_BYTES;
	RdpWriter Writer(this->pOut, WAVE_HEADER + uBytes);
	Writer.Byte(SOUND_WAVE);
	Writer.Byte(0);
	Writer.Word(WAVE_HEADER - 4 + uBytes);
	Writer.Word(uNow & 0xFFFF);
	Writer.Word(this->uFormat);
	Writer.Byte(this->uBlock);
	Writer.Zeros(3);
	Writer.Dword(uNow);
	Writer.Bytes(this->pBlock, uBytes);
	this->uLengths[this->uBlock] = this->uInBlock;
	this->uQueued += this->uInBlock;
	this->uBlock = (this->uBlock + 1) % SOUND_BLOCKS;
	this->uInBlock = 0;
	return this->Send(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
