////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPCLIPBOARD_CPP_
#define _RDPSERV_RDPCLIPBOARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpClipboard.h. The names in quotes are those of the documents MS-RDPECLIP and MS-RDPBCGR.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "RdpClipboard.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Messages
#define CLIP_READY				1		//"Monitor Ready"
#define CLIP_FORMATS			2		//"Format List": something was copied.
#define CLIP_FORMATS_ANSWER		3
#define CLIP_GIVE_DATA			4		//"Format Data Request"
#define CLIP_DATA				5		//"Format Data Response"
#define CLIP_CAPABILITIES		7
#define CLIP_GIVE_FILE			8		//"File Contents Request"
#define CLIP_FILE				9
#define CLIP_LOCK				10
#define CLIP_UNLOCK				11
#define ANSWER_GOOD				0x0001
#define ANSWER_FAILED			0x0002

#define FORMAT_UNICODE			13		//CF_UNICODETEXT of Windows.
#define FORMAT_FILES			0xC0F1	//Of TediOS. Names count for formats above 0xC000, and not numbers.
#define FORMAT_FILES_NAME		"FileGroupDescriptorW"
#define FORMAT_SHORT_NAME		32		//Bytes of the name of a format, if not both sides know long ones. Too short for that of files.
#define CAPABILITY_CLIPBOARD	1
#define CLIPBOARD_VERSION		2
#define CLIPBOARD_LONG_NAMES	0x0002
#define CLIPBOARD_FILES_PARTS	0x0004	//"CB_STREAM_FILECLIP_ENABLED"
#define CLIPBOARD_NO_PATHS		0x0008
#define CLIPBOARD_LOCKS			0x0010
#define CLIPBOARD_HUGE_FILES	0x0020

#define SMALL_MESSAGE			96		//The largest one that is no text and has no file, with the header.
#define MAX_BODY				65536	//Of most messages. The rest is left out.
#define MAX_FILE_BODY			(4 * PART_OF_FILE)
#define PART_OF_FILE			65536	//Files are read in such parts.
#define MAX_LIST_BODY			(50000 * FILE_ENTRY)
#define MOST_CHARACTERS			4		//That one of Unicode can become, like "(TM)".

#define TRY_TIMES				5		//The clipboard of Windows can be in use by an application.
#define TRY_TIME				300		//Milliseconds
#define ANSWER_TIME				10000	//Then it does not come any more.
#define BUSY_TIME				200

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpClipboard::RdpClipboard(RdpTransport *pTransport) : Channel(pTransport, 0), Sender(&this->Channel)
{
	this->pZone = NULL;
	this->bLongNames = false;
	this->bCanFiles = false;
	this->bCanLock = false;
	this->bGreeted = false;
	this->sProblem = NULL;
	this->uSeen = 0;
	this->uTellAgain = 0;
	this->uTellAt = 0;
	this->pText = NULL;
	this->pTextAt = NULL;
	this->pTextEnd = NULL;
	this->bTextUTF8 = false;
	memset(this->pFiles, 0, sizeof(this->pFiles));
	this->uFilesChange = 0;
	this->uLocks = NO_LOCK;
	this->uLock = NO_LOCK;
	this->pData = NULL;
	this->uBusyAt = 0;
	this->bWasBusy = false;
	this->uFormat = 0;
	this->uAsked = 0;
	this->bAskAgain = false;
	this->uAskedAt = 0;
	this->uAskLeft = 0;
	this->uAskAt = 0;
	this->bMessage = false;
	this->uHeader = 0;
	this->uType = 0;
	this->uFlags = 0;
	this->uLeft = 0;
	this->uUnit = 0;
	this->bHalf = false;
	this->uHighUnit = 0;
	this->bReturn = false;
	this->bTextEnd = false;
	this->bTooLong = false;
}

RdpClipboard::~RdpClipboard(void)
{
	this->Stop();
	free(this->pData);
}

void RdpClipboard::Stop(void)
{
	if(this->uFilesChange && Clipboard::Changes() == this->uFilesChange)
	{
		Clipboard::Clear(); //Nobody could paste them.
	}
	this->uFilesChange = 0;
	for(uint uSlot = 0; uSlot < FILEIN_LISTS; uSlot++)
	{
		delete this->pFiles[uSlot];
		this->pFiles[uSlot] = NULL;
	}
	this->Sender.Stop();
}

const char *RdpClipboard::TakeProblem(void)
{
	const char *sResult = this->sProblem ? this->sProblem : this->Sender.TakeProblem();
	this->sProblem = NULL;
	return sResult;
}

bool RdpClipboard::Start(uint uChannel, bool bShow, const RDPTIMEZONE *pNewZone)
{
	this->pZone = pNewZone;
	this->pData = (byte *)malloc(DRIVE_MAX_DATA);
	if(!this->pData || !this->Sender.Start(pNewZone) || !this->Channel.Open(uChannel, bShow))
	{
		return false;
	}
	byte Message[16];
	RdpWriter Body(Message, sizeof(Message));
	Body.Word(1);					//One capability.
	Body.Word(0);
	Body.Word(CAPABILITY_CLIPBOARD);
	Body.Word(12);
	Body.Dword(CLIPBOARD_VERSION);
	Body.Dword(CLIPBOARD_LONG_NAMES | CLIPBOARD_FILES_PARTS | CLIPBOARD_NO_PATHS | CLIPBOARD_LOCKS | CLIPBOARD_HUGE_FILES);
	this->Tell(CLIP_CAPABILITIES, 0, &Body);
	this->Tell(CLIP_READY, 0, NULL);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Without memory for it, the client gets no answer.
void RdpClipboard::Tell(uint uMessage, uint uMessageFlags, const RdpWriter *pBody)
{
	byte Message[SMALL_MESSAGE];
	RdpWriter Writer(Message, sizeof(Message));
	Writer.Word(uMessage);
	Writer.Word(uMessageFlags);
	Writer.Dword(pBody ? pBody->Length() : 0);
	if(pBody)
	{
		Writer.Bytes(pBody->Data(), pBody->Length());
	}
	(void)this->Channel.Add(&Writer);
}

void RdpClipboard::TellLock(uint uMessage, uint uNumber)
{
	byte Message[4];
	RdpWriter Body(Message, sizeof(Message));
	Body.Dword(uNumber);
	if(uNumber != NO_LOCK)
	{
		this->Tell(uMessage, 0, &Body);
	}
}

//For the text or the list of the files that the client has now.
void RdpClipboard::Ask(void)
{
	byte Message[4];
	RdpWriter Body(Message, sizeof(Message));
	Body.Dword(this->uFormat);
	this->TellLock(CLIP_UNLOCK, this->uLock); //Of files that never came.
	this->uLock = NO_LOCK;
	if(this->uFormat != FORMAT_UNICODE && this->bCanLock)
	{
		this->uLock = ++this->uLocks;
		this->TellLock(CLIP_LOCK, this->uLock);
	}
	this->Tell(CLIP_GIVE_DATA, 0, &Body);
	this->uAsked = this->uFormat;
	this->bAskAgain = false;
	this->uAskedAt = GetTickCount();
	this->uAskAt = 0;
}

//Tells the client when somebody has copied something in TediOS.
void RdpClipboard::CheckOwn(void)
{
	const uint uNow = Clipboard::Changes();
	if(uNow != this->uSeen)
	{
		this->uSeen = uNow;
		this->uTellAgain = TRY_TIMES;
		this->uTellAt = GetTickCount() | 1;
	}
	if(!this->uTellAt || (int)(GetTickCount() - this->uTellAt) < 0)
	{
		return;
	}
	this->uTellAt = 0;

	byte Message[SMALL_MESSAGE];
	RdpWriter Body(Message, sizeof(Message));
	uint uCount = 0;
	bool bMove = false;
	char **sPaths = (this->bCanFiles && this->bLongNames) ? Clipboard::GetFiles(&uCount, &bMove) : NULL;
	if(this->Sender.Offer(sPaths, uCount))
	{
		Body.Dword(FORMAT_FILES);
		for(const char *sChar = FORMAT_FILES_NAME; *sChar; sChar++)
		{
			Body.Word(*sChar);
		}
		Body.Word(0);
	}
	else if(Clipboard::HasText())
	{
		Body.Dword(FORMAT_UNICODE);
		Body.Zeros(this->bLongNames ? 2 : FORMAT_SHORT_NAME);	//It has no name.
	}
	else{
		return;
	}
	this->Tell(CLIP_FORMATS, 0, &Body);
}

bool RdpClipboard::Update(void)
{
	if(!this->Channel.IsOpen())
	{
		return true;
	}
	if(this->bGreeted)
	{
		this->CheckOwn();
	}
	if(this->uAskAt && (int)(GetTickCount() - this->uAskAt) >= 0)
	{
		this->Ask();
	}
	bool bBusy = this->Sender.IsBusy();
	this->Sender.Update();
	for(uint uSlot = 0; uSlot < FILEIN_LISTS; uSlot++)
	{
		if(this->pFiles[uSlot])
		{
			this->pFiles[uSlot]->Update(this->pData);
			bBusy = bBusy || this->pFiles[uSlot]->IsBusy();
		}
	}
	if(bBusy)
	{
		this->uBusyAt = GetTickCount();
	}
	this->bWasBusy = bBusy || (this->bWasBusy && GetTickCount() - this->uBusyAt < BUSY_TIME);
	return this->Channel.Update();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is all of it UTF-8, with at least one character that is not ASCII? A text file often is, and an editor copies it as it is. Text of code page 437
//	that looks the same by accident would be things like two characters for lines next to each other.
static bool IsUTF8(const char *pText, const char *pEnd)
{
	bool bAny = false;
	while(pText < pEnd)
	{
		const byte uFirst = (byte)*pText;
		const char *pStart = pText;
		(void)Charset::NextUTF8(&pText, pEnd);
		if(uFirst >= 0x80)
		{
			if(pText == pStart + 1)
			{
				return false;
			}
			bAny = true;
		}
	}
	return bAny;
}

//The next character of the text as Windows wants it: two units for the end of a line, and for characters above 0xFFFF.
uint RdpClipboard::NextUnits(ushort *pOut)
{
	const char cChar = *this->pTextAt;
	if(cChar == '\n' && (this->pTextAt == this->pText || this->pTextAt[-1] != '\r'))
	{
		this->pTextAt++;
		pOut[0] = '\r';
		pOut[1] = '\n';
		return 2;
	}
	uint uCode;
	if(this->bTextUTF8)
	{
		uCode = Charset::NextUTF8(&this->pTextAt, this->pTextEnd);
	}
	else{
		uCode = Charset::FromFont((byte)cChar);
		this->pTextAt++;
	}
	if(uCode >= 0x10000)
	{
		pOut[0] = (ushort)(0xD800 + ((uCode - 0x10000) >> 10));
		pOut[1] = (ushort)(0xDC00 + (uCode & 0x3FF));
		return 2;
	}
	pOut[0] = uCode ? (ushort)uCode : ' '; //A null would end the text.
	return 1;
}

//The client pastes a text. What it does not take holds up the next one.
void RdpClipboard::SendText(void)
{
	uint uLength = 0;
	this->pText = (this->Channel.Waiting() < CLIPBOARD_MAX_SIZE / 16) ? Clipboard::GetText(&uLength) : NULL;
	this->pTextEnd = this->pText + uLength;
	this->bTextUTF8 = uLength && IsUTF8(this->pText, this->pTextEnd);

	//The length comes first.
	ushort uUnits[2];
	uint uCount = 1;
	this->pTextAt = this->pText;
	while(this->pTextAt < this->pTextEnd)
	{
		uCount += this->NextUnits(uUnits);
	}
	const uint uBytes = CLIPBOARD_HEADER + uCount * sizeof(ushort);
	byte *pMessage = uLength ? (byte *)malloc(uBytes) : NULL;
	if(!pMessage)
	{
		free(this->pText);
		this->Tell(CLIP_DATA, ANSWER_FAILED, NULL);
		return;
	}
	RdpWriter Writer(pMessage, uBytes);
	Writer.Word(CLIP_DATA);
	Writer.Word(ANSWER_GOOD);
	Writer.Dword(uBytes - CLIPBOARD_HEADER);
	this->pTextAt = this->pText;
	while(this->pTextAt < this->pTextEnd)
	{
		uCount = this->NextUnits(uUnits);
		Writer.Word(uUnits[0]);
		if(uCount == 2)
		{
			Writer.Word(uUnits[1]);
		}
	}
	Writer.Word(0);
	free(this->pText);
	(void)this->Channel.AddOwn(pMessage, uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpClipboard::Receive(RdpReader *pIn)
{
	const uint uTotal = pIn->Dword();
	const uint uPieceFlags = pIn->Dword();
	if(!this->Channel.IsOpen() || pIn->Failed() || (uPieceFlags & PIECE_COMPRESSED))
	{
		return; //Compressed ones are not allowed.
	}
	if(uPieceFlags & PIECE_FIRST)
	{
		this->bMessage = uTotal >= CLIPBOARD_HEADER;
		this->uHeader = 0;
	}
	if(!this->bMessage)
	{
		return;
	}
	while(this->uHeader < CLIPBOARD_HEADER && pIn->Left())
	{
		this->Header[this->uHeader++] = (byte)pIn->Byte();
		if(this->uHeader == CLIPBOARD_HEADER)
		{
			this->ReadHeader();
		}
	}
	if(this->uHeader == CLIPBOARD_HEADER)
	{
		RdpReader Part = pIn->Part((pIn->Left() < this->uLeft) ? pIn->Left() : this->uLeft); //There can be more than its length.
		this->uLeft -= Part.Left();
		const bool bList = this->uType == CLIP_DATA && this->uAsked && this->uAsked != FORMAT_UNICODE;
		const uint uMost = bList ? MAX_LIST_BODY : (this->uType == CLIP_FILE) ? MAX_FILE_BODY : MAX_BODY;
		const uint uBytes = Part.Left();
		if(this->uType == CLIP_DATA && !bList)
		{
			this->ReadText(&Part);
		}
		else if(this->Body.Length() + uBytes > uMost || !this->Body.Reserve(uBytes))
		{
			this->bTooLong = true;
		}
		else{
			this->Body.Add((const char *)Part.Bytes(uBytes), uBytes);
			this->uAskedAt = bList ? GetTickCount() : this->uAskedAt;
		}
	}
	if(uPieceFlags & PIECE_LAST)
	{
		this->bMessage = false;
		if(this->uHeader == CLIPBOARD_HEADER)
		{
			this->FinishMessage();
		}
	}
}

void RdpClipboard::ReadHeader(void)
{
	RdpReader Reader(this->Header, CLIPBOARD_HEADER);
	this->uType = Reader.Word();
	this->uFlags = Reader.Word();
	this->uLeft = Reader.Dword();
	this->Body.Clear();
	this->bHalf = false;
	this->uHighUnit = 0;
	this->bReturn = false;
	this->bTextEnd = this->uType == CLIP_DATA && !this->uAsked; //Nobody has asked for it.
	this->bTooLong = false;
}

//Unicode, which becomes code page 437 here. A piece can end in the middle of a character.
void RdpClipboard::ReadText(RdpReader *pIn)
{
	this->uAskedAt = GetTickCount();
	if(this->bTextEnd || this->bTooLong)
	{
		return;
	}
	if(this->Body.Length() > CLIPBOARD_MAX_SIZE || !this->Body.Reserve((pIn->Left() / sizeof(ushort) + 1) * MOST_CHARACTERS))
	{
		this->bTooLong = true;
		this->Body.Clear();
		return;
	}
	while(pIn->Left())
	{
		if(!this->bHalf)
		{
			this->uUnit = pIn->Byte();
			this->bHalf = true;
			continue;
		}
		uint uCode = this->uUnit | (pIn->Byte() << 8);
		this->bHalf = false;
		if(!uCode)
		{
			this->bTextEnd = true;
			return;
		}
		if(uCode >= 0xD800 && uCode < 0xDC00)
		{
			this->uHighUnit = uCode;
			continue;
		}
		if(uCode >= 0xDC00 && uCode < 0xE000)
		{
			uCode = this->uHighUnit ? 0x10000 + ((this->uHighUnit - 0xD800) << 10) + (uCode - 0xDC00) : '?';
		}
		this->uHighUnit = 0;
		if(this->bReturn && uCode != '\n')
		{
			this->Body.Add('\n');
		}
		this->bReturn = uCode == '\r';
		if(uCode == '\n' || uCode == '\t')
		{
			this->Body.Add((char)uCode);
		}
		else if(uCode != '\r')
		{
			Charset::AddForFont(&this->Body, uCode);
		}
	}
}

void RdpClipboard::FinishMessage(void)
{
	RdpReader Reader((const byte *)this->Body.Text(), this->Body.Length());
	switch(this->uType)
	{
		case CLIP_CAPABILITIES:
			Reader.Skip(12);
		{
			const uint uCan = Reader.Dword();
			this->bLongNames = (uCan & CLIPBOARD_LONG_NAMES) != 0;
			this->bCanFiles = (uCan & CLIPBOARD_FILES_PARTS) != 0;
			this->bCanLock = (uCan & CLIPBOARD_LOCKS) != 0;
			break;
		}
		case CLIP_FORMATS:
			this->HandleFormats();
			break;
		case CLIP_FORMATS_ANSWER:
			if(!(this->uFlags & ANSWER_GOOD) && this->uTellAgain)
			{
				this->uTellAgain--;
				this->uTellAt = (GetTickCount() + TRY_TIME) | 1;
			}
			break;
		case CLIP_GIVE_DATA:
		{
			const uint uWanted = Reader.Dword();
			if(uWanted == FORMAT_FILES)
			{
				this->Sender.AskList();
			}
			else if(uWanted == FORMAT_UNICODE)
			{
				this->SendText();
			}
			else{
				this->Tell(CLIP_DATA, ANSWER_FAILED, NULL);
			}
			break;
		}
		case CLIP_DATA:
			this->HandleData();
			break;
		case CLIP_GIVE_FILE:
			this->Sender.AskFile(&Reader);
			break;
		case CLIP_FILE:
			this->HandleFile(&Reader);
			break;
		case CLIP_LOCK:
			this->Sender.Lock(Reader.Dword());
			break;
		case CLIP_UNLOCK:
			this->Sender.Unlock(Reader.Dword());
			break;
	}
}

//Somebody has copied something at the client.
void RdpClipboard::HandleFormats(void)
{
	uint uFound = 0;
	RdpReader Reader((const byte *)this->Body.Text(), this->Body.Length());
	while(Reader.Left() >= 4)
	{
		const uint uNext = Reader.Dword();
		uFound = (uNext == FORMAT_UNICODE && !uFound) ? uNext : uFound;
		if(!this->bLongNames)
		{
			Reader.Skip(FORMAT_SHORT_NAME);
			continue;
		}
		const char *sName = FORMAT_FILES_NAME;
		bool bFiles = this->bCanFiles;
		uint uCode;
		while((uCode = Reader.Word()) != 0)
		{
			bFiles = bFiles && uCode == (uint)*sName;
			sName += *sName ? 1 : 0;
		}
		uFound = (bFiles && !*sName && !Reader.Failed()) ? uNext : uFound; //These go before a text, which has only their names.
	}
	this->Tell(CLIP_FORMATS_ANSWER, ANSWER_GOOD, NULL);

	if(!this->bGreeted)
	{
		//What the client has goes first. Without one, it gets the one from here.
		this->bGreeted = true;
		this->uSeen = Clipboard::Changes();
		if(!uFound)
		{
			this->uTellAgain = TRY_TIMES;
			this->uTellAt = GetTickCount() | 1;
		}
	}
	if(!uFound)
	{
		return; //A picture. What is in the clipboard of TediOS stays.
	}
	this->uTellAt = 0;
	this->uFormat = uFound;
	this->uAskLeft = TRY_TIMES;
	if(this->uAsked && GetTickCount() - this->uAskedAt < ANSWER_TIME)
	{
		this->bAskAgain = true; //One at a time.
		return;
	}
	this->Ask();
}

//What the client was asked for.
void RdpClipboard::HandleData(void)
{
	const uint uWasAsked = this->uAsked;
	if(!uWasAsked)
	{
		return;
	}
	this->uAsked = 0;
	if(this->bAskAgain)
	{
		this->Body.Clear();
		this->Ask();
		return;
	}
	if(!(this->uFlags & ANSWER_GOOD))
	{
		if(this->uAskLeft)
		{
			this->uAskLeft--;
			this->uAskAt = (GetTickCount() + TRY_TIME) | 1;
		}
		return;
	}
	if(uWasAsked == FORMAT_UNICODE)
	{
		this->HandleText();
	}
	else{
		this->HandleFiles();
	}
	char *pOld = this->Body.Take(); //A long text would stay in memory.
	free(pOld);
}

void RdpClipboard::HandleText(void)
{
	if(this->bReturn && !this->bTooLong)
	{
		this->Body.Add('\n');
	}
	uint uChange = 0;
	if(this->bTooLong || !Clipboard::SetText(this->Body.Text(), this->Body.Length(), &uChange))
	{
		this->sProblem = "copied a text that is too long for the clipboard, or there is not enough memory";
	}
	else{
		this->uSeen = uChange; //The client knows this one.
	}
}

//The list of the files. They take the place of those before the last ones, which can still be pasting.
void RdpClipboard::HandleFiles(void)
{
	const uint uSlot = this->pFiles[0] ? (this->pFiles[0]->Slot() + 1) % FILEIN_LISTS : 0;
	this->DropFiles(FILEIN_LISTS - 1);
	const char *sError = "copied too many files for the clipboard";
	uint uChange = 0;
	RdpFilesIn *pNew = this->bTooLong ? NULL : new RdpFilesIn(&this->Channel, uSlot, this->uLock);
	if(!pNew || !pNew->Create((const byte *)this->Body.Text(), this->Body.Length(), this->pZone, &sError) || !pNew->ToClipboard(&uChange))
	{
		this->sProblem = sError;
		delete pNew;
		return; //The lock ends when the next ones are asked for.
	}
	this->uLock = NO_LOCK; //The new object has it.
	for(uint uPlace = FILEIN_LISTS - 1; uPlace > 0; uPlace--)
	{
		this->pFiles[uPlace] = this->pFiles[uPlace - 1];
	}
	this->pFiles[0] = pNew;
	this->uSeen = uChange;
	this->uFilesChange = uChange;
}

void RdpClipboard::DropFiles(uint uPlace)
{
	if(this->pFiles[uPlace])
	{
		this->TellLock(CLIP_UNLOCK, this->pFiles[uPlace]->Lock());
		delete this->pFiles[uPlace];
		this->pFiles[uPlace] = NULL;
	}
}

//A part of a file.
void RdpClipboard::HandleFile(RdpReader *pIn)
{
	const uint uNumber = pIn->Dword();
	for(uint uPlace = 0; uPlace < FILEIN_LISTS; uPlace++)
	{
		if(this->pFiles[uPlace] && this->pFiles[uPlace]->Slot() == (uNumber & (FILEIN_LISTS - 1)))
		{
			this->pFiles[uPlace]->Complete(uNumber, (this->uFlags & ANSWER_GOOD) && !pIn->Failed() && !this->bTooLong, pIn);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
