////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPSESSION_CPP_
#define _RDPSERV_RDPSESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpSession.h. The names in quotes are those of the document MS-RDPBCGR.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/TweetNaCl/NaCl.h"
#include "PlanarCodec.h"
#include "RdpServer.h"
#include "RdpSession.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PASSWORDS		6		//Wrong ones, then the connection ends.
#define POLL_TIME			50		//Milliseconds
#define SCREEN_TIME			10		//The same, while somebody is logged in: how old the picture can be.
#define DRIVE_TIME			1		//The same, while an application uses a file of the client, or the client one of this system: how long it can wait until the client hears of it.
#define INPUT_TIME			500		//That nobody takes the keys, until they push others out.
#define SEND_AT_ONCE		(512 * 1024)	//Bytes of the picture, then the keys and the mouse get their turn.
#define TILES_AT_ONCE		100		//The same: compressing them takes time too.
#define TOO_LARGE_TIME		500		//That the screen is larger than the window, until the picture is too: a desktop could be starting.
#define FOLLOW_TIME			100		//Between two sizes of the desktop, while somebody drags the window.
#define PACKETS_AT_ONCE		INPUT_EVENTS	//From the client, then the picture gets its turn.
#define STUCK_TIME			5000
#define PICTURE_BUFFER		65536
#define TILE_ROOM			(TILE_WIDTH * TILE_HEIGHT * 4 + 128)	//The largest packet with a tile.
#define FULL_ENOUGH			(PICTURE_BUFFER - TILE_ROOM)

//Messages of T.125, without the low two bits.
#define MCS_DISCONNECT		0x20
#define MCS_SEND_DATA		0x64
#define MCS_GOODBYE			0x2180	//"Disconnect Provider Ultimatum", asked for by the user.

//"Share Control", the low four bits.
#define SHARE_CONFIRM		3
#define SHARE_DATA			7
#define SHARE_DATA_TYPE		0x17
#define SHARE_DEACTIVATE	0x16

//"Share Data"
#define DATA_UPDATE			2
#define DATA_CONTROL		20
#define DATA_SYNCHRONIZE	31
#define DATA_POINTER		27
#define DATA_INPUT			28
#define DATA_REFRESH		33
#define DATA_SUPPRESS		35
#define DATA_SHUTDOWN		36
#define DATA_FONT_LIST		39
#define DATA_FONT_MAP		40
#define DATA_ERROR			47
#define CONTROL_REQUEST		1
#define CONTROL_GRANTED		2
#define CONTROL_COOPERATE	4

#define UPDATE_BITMAP		1
#define PICTURE_COMPRESSED	0x0401	//"BITMAP_COMPRESSION", without a header of its own.
#define UPDATE_COMPRESSED	0x80	//All of the update, by a BulkCompressor.
#define UPDATE_NO_POINTER	5
#define UPDATE_POINTER		6
#define POINTER_SYSTEM		1
#define POINTER_DEFAULT		0x7F00
#define CAPABILITY_GENERAL	1
#define GENERAL_FAST		0x0001
#define GENERAL_NO_HEADER	0x0400
#define CAPABILITY_BITMAP	2
#define BITMAP_NO_ALPHA		0x08

//Why a connection ends, "errorInfo". Remote Desktop has a sentence for each.
#define REASON_STOPPED		1		//Somebody ended it on this side.
#define REASON_LOGIN_TIME	4
#define REASON_OTHER_CLIENT	5
#define REASON_DENIED		7

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpSession::RdpSession(void) : Clip(&this->Transport), WindowSize(&this->Transport), Sounds(&this->Transport), Devices(&this->Transport)
{
	this->pServer = NULL;
	this->uIp = 0;
	this->sPeer[0] = '\0';
	memset(&this->Client, 0, sizeof(this->Client));
	this->pFont = NULL;
	this->pLargeFont = NULL;
	this->pPacket = (byte *)malloc(PICTURE_BUFFER);
	this->pTile = (byte *)malloc(TILE_ROOM);
	this->pPlanar = (byte *)malloc(TILE_ROOM);
	this->pBulk = (byte *)malloc(TILE_ROOM);
	this->bFastPicture = false;
	this->bNoHeader = false;
	this->bNoAlpha = false;
	this->uWantedWidth = 0;
	this->uWantedHeight = 0;
	this->uFollowedAt = 0;
	this->bTooLarge = false;
	this->uTooLargeAt = 0;
	this->pText = (ushort *)malloc(SCREEN_TEXT_BYTES);
	this->bReady = false;
	this->bPointer = true;
	this->bMore = false;
	this->bPending = false;
	this->uPendingSince = 0;
	this->bHidden = false;
	this->bLoggedIn = false;
	this->uWrong = 0;
	this->uThread = 0;
	this->uStarted = GetTickCount();
	this->uReplacedAt = 0;
	this->uReplaced = 0;
	this->uFinished = 0;
}

RdpSession::~RdpSession(void)
{
	WipeBytes(&this->Client, sizeof(this->Client));
	free(this->pPacket);
	free(this->pTile);
	free(this->pPlanar);
	free(this->pBulk);
	free(this->pText);
}

void RdpSession::Replace(void)
{
	this->uReplacedAt = GetTickCount();
	AtomicSwap(&this->uReplaced, 1);
}

bool RdpSession::IsStuck(void) const
{
	const uint uNow = GetTickCount();
	return this->uReplaced ? uNow - this->uReplacedAt > STUCK_TIME
		: !this->bLoggedIn && uNow - this->uStarted > 2 * this->pServer->Settings()->uLoginTime + STUCK_TIME; //Connecting has the same time.
}

//The text can have parts that the client sent: what is not a character that can be printed becomes a question mark.
void RdpSession::Log(const char *sFormat, ...)
{
	char sText[700];
	va_list Arguments;
	snprintf(sText, sizeof(sText), "%s ", this->sPeer);
	const uint uStart = strlen(sText);
	va_start(Arguments, sFormat);
	vsnprintf(sText + uStart, sizeof(sText) - uStart, sFormat, Arguments);
	va_end(Arguments);
	for(char *sChar = sText; *sChar; sChar++)
	{
		*sChar = (*sChar >= ' ' && *sChar < 127) ? *sChar : '?';
	}
	this->pServer->Log(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int RdpSession::ThreadProc(void *pArgument)
{
	RdpSession *pSession = (RdpSession *)pArgument;
	pSession->Run();
	pSession->Devices.Stop();
	pSession->Clip.Stop();
	pSession->pServer->ReleaseDrives(pSession);
	pSession->pServer->LoggedOut(pSession);
	pSession->Transport.Close();
	AtomicSwap(&pSession->uFinished, 1); //Now the server may free it.
	return 0;
}

void RdpSession::Run(void)
{
	SYSNETPEER Peer;
	char sIp[IP_TEXT_SIZE];
	const char *sWhy = "";
	memset(&Peer, 0, sizeof(Peer));
	this->Transport.Connection.GetPeer(&Peer);
	this->uIp = Peer.uRemoteIp;
	Network::FormatIp(Peer.uRemoteIp, sIp);
	snprintf(this->sPeer, sizeof(this->sPeer), "%s:%u", sIp, Peer.uRemotePort);

	this->pFont = this->pServer->TextFont();
	this->pLargeFont = this->pServer->LargeFont();
	const uint uTime = this->pServer->Settings()->uLoginTime;
	if(!this->pPacket || !this->pTile || !this->pPlanar || !this->pBulk || !this->pText || !this->Transport.Open(this->pServer->Certificate(), uTime)
		|| !RdpHandshake::Run(&this->Transport, &this->Client, uTime, &sWhy)
		|| !this->Picture.Create(this->Client.uWidth, this->Client.uHeight)
		|| !RdpHandshake::SendCapabilities(&this->Transport, &this->Client))
	{
		sWhy = *sWhy ? sWhy : this->Transport.Error();
		this->Log("did not connect: %s", *sWhy ? sWhy : "it went away");
		return;
	}
	this->Log("connected from %s with %s, %u x %u, %u bits", this->Client.sName, this->Transport.Connection.Version(), this->Client.uWidth,
		this->Client.uHeight, this->Client.uBits);
	this->Serve();
	this->Log("disconnected%s%s", *this->Transport.Error() ? ": " : "", this->Transport.Error());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpSession::Serve(void)
{
	const uint uServed = GetTickCount();
	for(;;)
	{
		if(this->pServer->Stopping() || this->uReplaced)
		{
			this->Goodbye(this->uReplaced ? REASON_OTHER_CLIENT : REASON_STOPPED);
			return;
		}
		if(!this->bLoggedIn && GetTickCount() - uServed >= this->pServer->Settings()->uLoginTime)
		{
			this->Log("did not log in in time");
			this->Goodbye(REASON_LOGIN_TIME);
			return;
		}

		//Everything that has come, and only then the picture: a mouse that moves sends more than there could be pictures.
		RdpReader Reader;
		byte uFirst;
		uint uWait = (this->bMore || this->Clip.HasMore() || this->Devices.HasMore()) ? 0
			: (this->Devices.IsBusy() || this->Clip.IsBusy()) ? DRIVE_TIME : this->bLoggedIn ? SCREEN_TIME : POLL_TIME;
		for(uint uPacket = 0; uPacket < PACKETS_AT_ONCE; uPacket++)
		{
			const uint uKind = this->Transport.Receive(&Reader, &uFirst, uWait);
			if(uKind == RDP_NOTHING)
			{
				break;
			}
			if(uKind == RDP_CLOSED || !this->HandlePacket(uKind, &Reader, uFirst))
			{
				return;
			}
			uWait = 0;
		}
		if(this->bLoggedIn)
		{
			this->SendInput();
		}
		if(this->bLoggedIn && !this->Sounds.Update(this->pServer, this))
		{
			return;
		}
		if(this->bLoggedIn && !this->UpdateDevices())
		{
			return;
		}
		if(!this->bReady)
		{
			continue;
		}
		if(!this->bLoggedIn && !this->HandleInput())
		{
			this->Goodbye(REASON_DENIED);
			return;
		}
		if(this->bLoggedIn && !this->UpdateScreen())
		{
			if(this->uReplaced)
			{
				continue; //Another client has it now.
			}
			this->Log("the screen can not be read any more");
			this->Goodbye(REASON_STOPPED);
			return;
		}
		if(this->bReady && (!this->UpdateClipboard() || !this->SendPicture(false)))
		{
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpSession::HandlePacket(uint uKind, RdpReader *pIn, byte uFirst)
{
	if(uKind == RDP_FAST_PACKET)
	{
		if(this->bReady || this->bLoggedIn)
		{
			this->Input.ReadFast(pIn, uFirst);
		}
		return true;
	}
	const uint uMessage = pIn->Byte() & 0xFC;
	if(uMessage == MCS_DISCONNECT)
	{
		return false;
	}
	if(uMessage != MCS_SEND_DATA)
	{
		return true;
	}
	pIn->Skip(2);
	const uint uChannel = pIn->BigWord();
	pIn->Skip(1);
	RdpReader Data = pIn->Part(pIn->PackedLength());
	if(uChannel == this->Client.uClipboard && this->bLoggedIn)
	{
		this->Clip.Receive(&Data);
	}
	if(uChannel == this->Client.uDynamic && this->bLoggedIn)
	{
		return this->WindowSize.Receive(&Data);
	}
	if(uChannel == this->Client.uSound && this->bLoggedIn)
	{
		return this->Sounds.Receive(&Data);
	}
	if(uChannel == this->Client.uDevices && this->bLoggedIn)
	{
		this->Devices.Receive(&Data);
	}
	if(uChannel != RDP_CHANNEL)
	{
		return true;
	}

	Data.Skip(2);
	const uint uType = Data.Word() & 15;
	Data.Skip(2);
	if(uType == SHARE_CONFIRM)
	{
		this->ReadAnswer(&Data);
	}
	return uType != SHARE_DATA || this->HandleData(&Data);
}

//"Confirm Active": what the client can do.
void RdpSession::ReadAnswer(RdpReader *pIn)
{
	pIn->Skip(6);
	const uint uName = pIn->Word();
	pIn->Skip(2 + uName);
	const uint uSets = pIn->Word();
	pIn->Skip(2);
	for(uint uSet = 0; uSet < uSets && pIn->Left() >= 4; uSet++)
	{
		const uint uNumber = pIn->Word();
		const uint uLength = pIn->Word();
		RdpReader Set = pIn->Part((uLength > 4) ? uLength - 4 : 0);
		if(uNumber == CAPABILITY_GENERAL)
		{
			Set.Skip(10);
			const uint uExtra = Set.Word();
			this->bFastPicture = (uExtra & GENERAL_FAST) != 0;
			this->bNoHeader = (uExtra & GENERAL_NO_HEADER) != 0;
		}
		else if(uNumber == CAPABILITY_BITMAP)
		{
			Set.Skip(19);
			this->bNoAlpha = (Set.Byte() & BITMAP_NO_ALPHA) != 0;
		}
	}
}

bool RdpSession::HandleData(RdpReader *pIn)
{
	byte Message[128];
	RdpWriter Writer(Message, sizeof(Message));
	pIn->Skip(8);
	const uint uType = pIn->Byte();
	pIn->Skip(3);
	switch(uType)
	{
		case DATA_SYNCHRONIZE:
			this->BeginShare(&Writer, DATA_SYNCHRONIZE);
			Writer.Word(1);
			Writer.Word(this->Client.uUser);
			return this->SendShare(&Writer);
		case DATA_CONTROL:
		{
			const uint uAction = pIn->Word();
			if(uAction != CONTROL_REQUEST && uAction != CONTROL_COOPERATE)
			{
				return true;
			}
			const bool bRequest = uAction == CONTROL_REQUEST;
			this->BeginShare(&Writer, DATA_CONTROL);
			Writer.Word(bRequest ? CONTROL_GRANTED : CONTROL_COOPERATE);
			Writer.Word(bRequest ? this->Client.uUser : 0);
			Writer.Dword(bRequest ? RDP_SERVER_USER : 0);
			return this->SendShare(&Writer);
		}
		case DATA_FONT_LIST:	//The last step of the start.
			this->BeginShare(&Writer, DATA_FONT_MAP);
			Writer.Word(0);
			Writer.Word(0);
			Writer.Word(3);
			Writer.Word(4);
			return this->SendShare(&Writer) && this->FinishStart();
		case DATA_INPUT:
			if(this->bReady || this->bLoggedIn)
			{
				this->Input.ReadNormal(pIn);
			}
			return true;
		case DATA_REFRESH:
			this->Picture.AllChanged();
			return true;
		case DATA_SUPPRESS:
			this->bHidden = pIn->Byte() == 0;
			if(!this->bHidden)
			{
				this->Picture.AllChanged();
			}
			return true;
		case DATA_SHUTDOWN:		//The user closes the window.
			this->Goodbye(0);
			return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The client is ready for the picture. If it has sent a password, that is tried first. Also after a change of the size.
bool RdpSession::FinishStart(void)
{
	if(this->bReady)
	{
		return true;
	}
	this->bReady = true;
	if(this->bLoggedIn)
	{
		this->Picture.AllChanged();
		return true;
	}
	const bool bGood = this->Client.bPassword && this->TryPassword(this->Client.sPassword);
	WipeBytes(this->Client.sPassword, sizeof(this->Client.sPassword));
	if(!bGood)
	{
		this->Picture.FillRect(0, 0, this->Picture.Width(), this->Picture.Height(), COLOR_DESKTOP);
		this->DrawLogin();
	}
	return true;
}

void RdpSession::DrawLogin(void)
{
	this->Login.Draw(&this->Picture, this->pFont, this->pLargeFont);
}

bool RdpSession::TryPassword(const char *sPassword)
{
	if(!this->pServer->Password()->Check(this->uIp, sPassword))
	{
		this->uWrong++;
		this->Log("gave a wrong password");
		this->Login.SetMessage("That password is wrong.", true);
		return false;
	}
	const bool bFollow = this->pServer->Settings()->bFollowWindow;
	this->uWantedWidth = bFollow ? this->Client.uWidth : 0;
	this->uWantedHeight = bFollow ? this->Client.uHeight : 0;
	if(!this->pServer->LoggedIn(this, this->uWantedWidth, this->uWantedHeight))
	{
		this->Log("can not see the screen: another application has it");
		this->Login.SetMessage("Another application has the screen.", true);
		return false;
	}
	this->bLoggedIn = true;
	if(this->Client.uClipboard && this->pServer->Settings()->bClipboard)
	{
		(void)this->Clip.Start(this->Client.uClipboard, this->Client.bShowClipboard, &this->Client.Zone);
	}
	if(this->Client.uSound && this->pServer->Settings()->bSound)
	{
		(void)this->Sounds.Start(this->Client.uSound, this->Client.bShowSound);
	}
	if(this->Client.uDevices && this->pServer->Settings()->bDrives)
	{
		(void)this->Devices.Start(this->Client.uDevices, this->Client.bShowDevices, this->Client.sName, &this->Client.Zone);
	}
	if(this->Client.uDynamic && bFollow)
	{
		(void)this->WindowSize.Start(this->Client.uDynamic, this->Client.bShowDynamic); //If the client has gone, the next message fails too.
	}
	this->Input.RepeatLocks();
	this->Log("logged in");
	return true;
}

//False after too many wrong passwords.
bool RdpSession::HandleInput(void)
{
	INPUTEVENT Event;
	bool bAny = false;
	while(!this->bLoggedIn && this->Input.Next(&Event))
	{
		bAny = true;
		if(this->Login.Handle(&Event, &this->Picture))
		{
			this->Login.SetMessage("One moment...", false); //Checking takes a while, on purpose.
			this->DrawLogin();
			if(!this->SendPicture(true))
			{
				return false;
			}
			this->TryPassword(this->Login.Password());
			if(this->uWrong >= MAX_PASSWORDS)
			{
				return false;
			}
		}
	}
	if(bAny && !this->bLoggedIn)
	{
		this->DrawLogin();
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives the keys and the mouse to the system. What it has no room for stays until the next time.
void RdpSession::SendInput(void)
{
	for(;;)
	{
		if(!this->bPending)
		{
			if(!this->Input.Next(&this->Pending))
			{
				return;
			}
			if(this->Pending.Input.uType == SCREENINPUT_MOUSE)
			{
				this->Pending.Input.iX -= this->View.Left();
				this->Pending.Input.iY -= this->View.Top();
			}
			this->bPending = true;
			this->uPendingSince = GetTickCount();
		}
		if(!this->pServer->SendInput(this, &this->Pending.Input, GetTickCount() - this->uPendingSince >= INPUT_TIME))
		{
			return;
		}
		this->bPending = false;
	}
}

//Gives the desktop the size of the window of the client, if that has changed.
void RdpSession::FollowWindow(void)
{
	const uint uNow = GetTickCount();
	if(!this->WindowSize.HasSize() || uNow - this->uFollowedAt < FOLLOW_TIME)
	{
		return;
	}
	uint uWidth, uHeight;
	this->WindowSize.TakeSize(&uWidth, &uHeight);
	if(uWidth == this->uWantedWidth && uHeight == this->uWantedHeight)
	{
		return; //Somebody can have set another size in the preferences since then.
	}
	this->uFollowedAt = uNow;
	this->uWantedWidth = uWidth;
	this->uWantedHeight = uHeight;
	this->pServer->SetScreenSize(this, uWidth, uHeight);
}

//What the screen of the system displays now. False if it is not for this client any more.
bool RdpSession::UpdateScreen(void)
{
	SYSSCREENSTATE State;
	this->FollowWindow();
	for(;;)
	{
		if(!this->pServer->ReadScreen(this, &State, this->View.Pixels(), this->View.Width(), this->View.Height(), this->pText))
		{
			return false;
		}
		if(State.bText || (State.uWidth == this->View.Width() && State.uHeight == this->View.Height()))
		{
			break;
		}
		if(!this->View.Create(State.uWidth, State.uHeight))
		{
			return false;
		}
	}

	//The picture keeps the size of the window, unless the screen is larger.
	const uint uWidth = State.bText ? State.uWidth * TEXT_CELL_WIDTH : State.uWidth;
	const uint uHeight = State.bText ? State.uHeight * TEXT_CELL_HEIGHT : State.uHeight;
	const bool bFits = uWidth <= this->uWantedWidth && uHeight <= this->uWantedHeight;
	if(!bFits && !this->bTooLarge)
	{
		this->uTooLargeAt = GetTickCount();
	}
	this->bTooLarge = !bFits;
	if(!bFits && this->uWantedWidth && GetTickCount() - this->uTooLargeAt < TOO_LARGE_TIME)
	{
		this->View.DrawAll(); //Later, what has changed now counts too.
		return true;
	}
	const uint uPictureWidth = bFits ? this->uWantedWidth : uWidth;
	const uint uPictureHeight = bFits ? this->uWantedHeight : uHeight;
	if(uPictureWidth != (uint)this->Picture.Width() || uPictureHeight != (uint)this->Picture.Height())
	{
		this->View.DrawAll();
		return this->Resize(uPictureWidth, uPictureHeight); //The picture comes when the client has agreed.
	}
	this->View.Draw(&this->Picture, &State, this->pText);
	const bool bShow = State.bText || State.bPointer;
	return bShow == this->bPointer || this->SendPointer(bShow);
}

//False if the client has gone.
bool RdpSession::UpdateClipboard(void)
{
	const char *sProblem = this->Clip.TakeProblem();
	if(sProblem)
	{
		this->Log(sProblem);
	}
	return !this->bLoggedIn || this->Clip.Update();
}

//False if the client has gone.
bool RdpSession::UpdateDevices(void)
{
	const bool bResult = this->Devices.Update(this->pServer->TakeDrives(this));
	if(this->Devices.News())
	{
		this->Log("%s", this->Devices.News());
	}
	return bResult;
}

//RDP starts again for this, without a new connection: the client answers like the first time, until FinishStart().
bool RdpSession::Resize(uint uWidth, uint uHeight)
{
	byte Message[64];
	RdpWriter Writer(Message, sizeof(Message));
	RdpTransport::BeginData(&Writer, RDP_CHANNEL);
	Writer.Word(13);				//The length: "Deactivate All"
	Writer.Word(SHARE_DEACTIVATE);
	Writer.Word(RDP_SERVER_USER);
	Writer.Dword(RDP_SHARE);
	Writer.Word(1);
	Writer.Byte(0);
	RdpTransport::EndData(&Writer);
	this->bReady = false;
	this->bPointer = true;
	this->bMore = false;
	this->Bulk.Forget();
	this->Client.uWidth = uWidth;
	this->Client.uHeight = uHeight;
	return this->Picture.Create(uWidth, uHeight) && this->Transport.Send(&Writer) && RdpHandshake::SendCapabilities(&this->Transport, &this->Client);
}

//The pointer of the client: its own one, or none for a game that hides it.
bool RdpSession::SendPointer(bool bShow)
{
	byte Message[64];
	RdpWriter Writer(Message, sizeof(Message));
	this->bPointer = bShow;
	if(this->bFastPicture)
	{
		Writer.Byte(0);
		Writer.Byte(5);				//The length.
		Writer.Byte(bShow ? UPDATE_POINTER : UPDATE_NO_POINTER);
		Writer.Word(0);
		return this->Transport.Send(&Writer);
	}
	this->BeginShare(&Writer, DATA_POINTER);
	Writer.Word(POINTER_SYSTEM);
	Writer.Word(0);
	Writer.Dword(bShow ? POINTER_DEFAULT : 0);
	return this->SendShare(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpSession::BeginShare(RdpWriter *pWriter, uint uType)
{
	RdpTransport::BeginData(pWriter, RDP_CHANNEL);
	pWriter->Word(0);				//The length, by SendShare().
	pWriter->Word(SHARE_DATA_TYPE);
	pWriter->Word(RDP_SERVER_USER);
	pWriter->Dword(RDP_SHARE);
	pWriter->Byte(0);
	pWriter->Byte(1);
	pWriter->Word(0);				//The length of what follows, also there.
	pWriter->Byte(uType);
	pWriter->Byte(0);
	pWriter->Word(0);
}

bool RdpSession::SendShare(RdpWriter *pWriter)
{
	const uint uStart = 15;			//After the headers of BeginData().
	const uint uLength = pWriter->Length() - uStart;
	pWriter->SetWord(uStart, uLength);
	pWriter->SetWord(uStart + 12, uLength - 14);
	RdpTransport::EndData(pWriter);
	return this->Transport.Send(pWriter);
}

//Says why, if the client can display that, and ends the connection. 0 is no reason.
void RdpSession::Goodbye(uint uReason)
{
	byte Message[64];
	if(uReason && this->bReady && this->Client.bTellsErrors)
	{
		RdpWriter Writer(Message, sizeof(Message));
		this->BeginShare(&Writer, DATA_ERROR);
		Writer.Dword(uReason);
		this->SendShare(&Writer);
	}
	RdpWriter Writer(Message, sizeof(Message));
	RdpTransport::Begin(&Writer);
	Writer.BigWord(MCS_GOODBYE);
	RdpTransport::End(&Writer);
	this->Transport.Send(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Without what is outside of the picture.
static int TileWidth(const Surface *pSurface, int iX)
{
	return (pSurface->Width() - iX < TILE_WIDTH) ? pSurface->Width() - iX : TILE_WIDTH;
}

static int TileHeight(const Surface *pSurface, int iY)
{
	return (pSurface->Height() - iY < TILE_HEIGHT) ? pSurface->Height() - iY : TILE_HEIGHT;
}

static int PaddedWidth(int iWidth)
{
	return (iWidth + 3) & ~3;
}

//A "Bitmap Update" with one tile, without its uBytes of pixels.
static void WriteTileHeader(RdpWriter *pWriter, const Surface *pSurface, int iX, int iY, uint uBits, uint uFlags, uint uBytes)
{
	const int iWidth = TileWidth(pSurface, iX);
	const int iHeight = TileHeight(pSurface, iY);
	pWriter->Word(UPDATE_BITMAP);
	pWriter->Word(1);
	pWriter->Word(iX);
	pWriter->Word(iY);
	pWriter->Word(iX + iWidth - 1);
	pWriter->Word(iY + iHeight - 1);
	pWriter->Word(PaddedWidth(iWidth));
	pWriter->Word(iHeight);
	pWriter->Word(uBits);
	pWriter->Word(uFlags);
	pWriter->Word(uBytes);
}

//Its pixels as they are, with the lowest row first.
static void WriteTile(RdpWriter *pWriter, const Surface *pSurface, int iX, int iY, uint uBits)
{
	const int iWidth = TileWidth(pSurface, iX);
	const int iHeight = TileHeight(pSurface, iY);
	const int iPadded = PaddedWidth(iWidth);
	WriteTileHeader(pWriter, pSurface, iX, iY, uBits, 0, iPadded * iHeight * uBits / 8);
	for(int iRow = iHeight - 1; iRow >= 0; iRow--)
	{
		const uint *pRow = pSurface->Row(iY + iRow) + iX;
		uint uPacked[TILE_WIDTH];
		byte *pOut = (byte *)uPacked;
		for(int iColumn = 0; iColumn < iPadded; iColumn++)
		{
			const uint uColor = (iColumn < iWidth) ? pRow[iColumn] : 0;
			if(uBits == 16)
			{
				const uint uSmall = ((uColor >> 8) & 0xF800) | ((uColor >> 5) & 0x07E0) | ((uColor >> 3) & 0x001F);
				*pOut++ = (byte)uSmall;
				*pOut++ = (byte)(uSmall >> 8);
				continue;
			}
			*pOut++ = (byte)uColor;
			*pOut++ = (byte)(uColor >> 8);
			*pOut++ = (byte)(uColor >> 16);
			if(uBits == 32)
			{
				*pOut++ = 0;
			}
		}
		pWriter->Bytes(uPacked, iPadded * uBits / 8);
	}
}

/*
    There are two ways to make it smaller. A BulkCompressor alone is best for windows and text, of which it finds most in the tiles before. When a
        PlanarCodec makes it smaller than that, like for photos, the BulkCompressor gets what that one made.
*/
void RdpSession::PutTile(RdpWriter *pWriter, int iX, int iY)
{
	const uint uBits = this->Client.uBits;
	RdpWriter Tile(this->pTile, TILE_ROOM);
	WriteTile(&Tile, &this->Picture, iX, iY, uBits);

	const uint uHeader = 22;
	const int iWidth = TileWidth(&this->Picture, iX);
	const int iHeight = TileHeight(&this->Picture, iY);
	RdpWriter Planar(this->pPlanar, TILE_ROOM);
	uint uPlanar = 0;
	if(uBits == 32 && this->bNoHeader)
	{
		uPlanar = PlanarCodec::Compress(this->Picture.Row(iY) + iX, this->Picture.Width(), iWidth, iHeight, PaddedWidth(iWidth), !this->bNoAlpha,
			this->pPlanar + uHeader, Tile.Length() - uHeader - 1);
	}
	if(uPlanar)
	{
		WriteTileHeader(&Planar, &this->Picture, iX, iY, uBits, PICTURE_COMPRESSED, uPlanar);
		Planar.Skip(uPlanar);
	}
	const RdpWriter *pBest = uPlanar ? &Planar : &Tile;

	//A fast packet: its length, and then the kind of update with its length.
	uint uFlags = 0;
	uint uBulk = 0;
	if(this->Client.bBulk)
	{
		uBulk = this->Bulk.Compress(Tile.Data(), Tile.Length(), this->pBulk, pBest->Length(), &uFlags);
		uBulk = (uBulk || !uPlanar) ? uBulk : this->Bulk.Compress(Planar.Data(), Planar.Length(), this->pBulk, TILE_ROOM, &uFlags);
	}
	const uint uBytes = uBulk ? uBulk : pBest->Length();
	pWriter->Byte(0);
	pWriter->BigWord(0x8000 | (6 + (uBulk ? 1 : 0) + uBytes));
	pWriter->Byte(UPDATE_BITMAP | (uBulk ? UPDATE_COMPRESSED : 0));
	if(uBulk)
	{
		pWriter->Byte(uFlags);
	}
	pWriter->Word(uBytes);
	pWriter->Bytes(uBulk ? this->pBulk : pBest->Data(), uBytes);
}

//The tiles that have changed, several packets at once. Not too many of them, so that keys and the mouse do not wait, but for bAll.
bool RdpSession::SendPicture(bool bAll)
{
	int iX, iY;
	uint uSent = 0;
	uint uTiles = 0;
	this->bMore = false;
	if(this->bHidden)
	{
		return true;
	}
	RdpWriter Writer(this->pPacket, PICTURE_BUFFER);
	while(this->Picture.NextTile(&iX, &iY))
	{
		uTiles++;
		if(!this->bFastPicture)
		{
			RdpWriter Slow(this->pPacket, PICTURE_BUFFER);
			this->BeginShare(&Slow, DATA_UPDATE);
			WriteTile(&Slow, &this->Picture, iX, iY, this->Client.uBits);
			uSent += Slow.Length();
			if(!this->SendShare(&Slow))
			{
				return false;
			}
			if(!bAll && (uSent >= SEND_AT_ONCE || uTiles >= TILES_AT_ONCE))
			{
				this->bMore = true;
				break;
			}
			continue;
		}

		const uint uStart = Writer.Length();
		this->PutTile(&Writer, iX, iY);
		uSent += Writer.Length() - uStart;
		if(Writer.Length() > FULL_ENOUGH)
		{
			if(!this->Transport.Send(&Writer))
			{
				return false;
			}
			Writer = RdpWriter(this->pPacket, PICTURE_BUFFER);
		}
		if(!bAll && (uSent >= SEND_AT_ONCE || uTiles >= TILES_AT_ONCE))
		{
			this->bMore = true;
			break;
		}
	}
	return Writer.Length() == 0 || this->Transport.Send(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
