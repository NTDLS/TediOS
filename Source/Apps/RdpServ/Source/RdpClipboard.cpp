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
#define ANSWER_GOOD				0x0001
#define ANSWER_FAILED			0x0002

#define FORMAT_UNICODE			13		//CF_UNICODETEXT of Windows.
#define FORMAT_SHORT_NAME		32		//Bytes of the name of a format, if not both sides know long ones.
#define CAPABILITY_CLIPBOARD	1
#define CLIPBOARD_VERSION		2
#define CLIPBOARD_LONG_NAMES	0x0002

//Each piece of a message has its own header, "Channel PDU Header".
#define PIECE_FIRST				0x0001
#define PIECE_LAST				0x0002
#define PIECE_SHOW				0x0010
#define PIECE_COMPRESSED		0x00200000
#define PIECE_SIZE				1600
#define PIECE_ROOM				(PIECE_SIZE + 64)	//With all headers.

#define PACKET_BUFFER			(32 * PIECE_ROOM)
#define MAX_BODY				65536	//Of a message without text. The rest is left out, the formats of text come first.
#define MOST_CHARACTERS			4		//That one of Unicode can become, like "(TM)".

#define TRY_TIMES				5		//The clipboard of Windows can be in use by an application.
#define TRY_TIME				300		//Milliseconds
#define ANSWER_TIME				10000	//Then it does not come any more.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpClipboard::RdpClipboard(RdpTransport *pNewTransport)
{
	this->pTransport = pNewTransport;
	this->uChannel = 0;
	this->bShow = false;
	this->bLongNames = false;
	this->bGreeted = false;
	this->sProblem = NULL;
	this->uSeen = 0;
	this->uTellAgain = 0;
	this->uTellAt = 0;
	this->uWaiting = 0;
	this->pPacket = NULL;
	this->pText = NULL;
	this->pTextAt = NULL;
	this->pTextEnd = NULL;
	this->bTextUTF8 = false;
	this->uUnitsLeft = 0;
	this->uTextTotal = 0;
	this->bTextStart = false;
	this->uUnitKept = 0;
	this->bUnitKept = false;
	this->bAsked = false;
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
	free(this->pText);
	free(this->pPacket);
}

const char *RdpClipboard::TakeProblem(void)
{
	const char *sResult = this->sProblem;
	this->sProblem = NULL;
	return sResult;
}

bool RdpClipboard::Start(uint uNewChannel, bool bNewShow)
{
	this->pPacket = (byte *)malloc(PACKET_BUFFER);
	if(!this->pPacket)
	{
		return false;
	}
	this->uChannel = uNewChannel;
	this->bShow = bNewShow;

	byte Message[CLIPBOARD_SMALL];
	RdpWriter Body(Message, sizeof(Message));
	Body.Word(1);					//One capability.
	Body.Word(0);
	Body.Word(CAPABILITY_CLIPBOARD);
	Body.Word(12);
	Body.Dword(CLIPBOARD_VERSION);
	Body.Dword(CLIPBOARD_LONG_NAMES);
	this->Queue(CLIP_CAPABILITIES, 0, &Body);
	this->Queue(CLIP_READY, 0, NULL);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts a message where Update() finds it. A client that asks for more than it takes gets no answer.
void RdpClipboard::Queue(uint uMessage, uint uMessageFlags, const RdpWriter *pBody)
{
	if(this->uWaiting == CLIPBOARD_WAITING)
	{
		return;
	}
	SMALLMESSAGE *pMessage = &this->Waiting[this->uWaiting];
	RdpWriter Writer(pMessage->Data, sizeof(pMessage->Data));
	Writer.Word(uMessage);
	Writer.Word(uMessageFlags);
	Writer.Dword(pBody ? pBody->Length() : 0);
	if(pBody)
	{
		Writer.Bytes(pBody->Data(), pBody->Length());
	}
	pMessage->uBytes = Writer.Length();
	this->uWaiting += Writer.Failed() ? 0 : 1;
}

void RdpClipboard::AskForText(void)
{
	byte Message[8];
	RdpWriter Body(Message, sizeof(Message));
	Body.Dword(FORMAT_UNICODE);
	this->Queue(CLIP_GIVE_DATA, 0, &Body);
	this->bAsked = true;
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
	if(!Clipboard::HasText())
	{
		return;
	}
	byte Message[CLIPBOARD_SMALL];
	RdpWriter Body(Message, sizeof(Message));
	Body.Dword(FORMAT_UNICODE);
	Body.Zeros(this->bLongNames ? 2 : FORMAT_SHORT_NAME);	//It has no name.
	this->Queue(CLIP_FORMATS, 0, &Body);
}

bool RdpClipboard::Update(void)
{
	if(!this->uChannel)
	{
		return true;
	}
	if(this->bGreeted)
	{
		this->CheckOwn();
	}
	if(this->uAskAt && (int)(GetTickCount() - this->uAskAt) >= 0)
	{
		this->AskForText();
	}
	//The pieces of two messages can not be mixed.
	return this->HasMore() ? this->SendText() : this->SendWaiting();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One piece of a message, after its header.
static void BeginPiece(RdpWriter *pWriter, uint uChannel, uint uTotal, uint uFlags)
{
	RdpTransport::BeginData(pWriter, uChannel);
	pWriter->Dword(uTotal);
	pWriter->Dword(uFlags);
}

bool RdpClipboard::SendWaiting(void)
{
	for(uint uMessage = 0; uMessage < this->uWaiting; uMessage++)
	{
		byte Packet[CLIPBOARD_SMALL + 64];
		RdpWriter Writer(Packet, sizeof(Packet));
		const SMALLMESSAGE *pMessage = &this->Waiting[uMessage];
		BeginPiece(&Writer, this->uChannel, pMessage->uBytes, PIECE_FIRST | PIECE_LAST | (this->bShow ? PIECE_SHOW : 0));
		Writer.Bytes(pMessage->Data, pMessage->uBytes);
		RdpTransport::EndData(&Writer);
		if(!this->pTransport->Send(&Writer))
		{
			return false;
		}
	}
	this->uWaiting = 0;
	return true;
}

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
	if(this->pTextAt >= this->pTextEnd)
	{
		pOut[0] = 0;
		return 1;
	}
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

//The client pastes. It gets a copy, which can not change meanwhile.
void RdpClipboard::StartText(void)
{
	uint uLength = 0;
	if(!this->HasMore()) //One at a time.
	{
		this->pText = Clipboard::GetText(&uLength);
	}
	if(!uLength)
	{
		this->Queue(CLIP_DATA, ANSWER_FAILED, NULL);
		return;
	}
	this->pTextEnd = this->pText + uLength;
	this->bTextUTF8 = IsUTF8(this->pText, this->pTextEnd);
	this->bUnitKept = false;

	//The length comes first.
	ushort uUnits[2];
	uint uCount = 1;
	this->pTextAt = this->pText;
	while(this->pTextAt < this->pTextEnd)
	{
		uCount += this->NextUnits(uUnits);
	}
	this->pTextAt = this->pText;
	this->uUnitsLeft = uCount;
	this->bTextStart = true;
	this->uTextTotal = CLIPBOARD_HEADER + uCount * sizeof(ushort);
}

void RdpClipboard::EndText(void)
{
	free(this->pText);
	this->pText = NULL;
	this->pTextAt = NULL;
	this->pTextEnd = NULL;
}

//As much as fits in the buffer, then the picture gets its turn.
bool RdpClipboard::SendText(void)
{
	RdpWriter Writer(this->pPacket, PACKET_BUFFER);
	bool bFirst = this->bTextStart;
	this->bTextStart = false;
	while(this->uUnitsLeft && Writer.Length() + PIECE_ROOM <= PACKET_BUFFER)
	{
		const uint uRoom = (PIECE_SIZE - (bFirst ? CLIPBOARD_HEADER : 0)) / sizeof(ushort);
		const uint uUnits = (this->uUnitsLeft < uRoom) ? this->uUnitsLeft : uRoom;
		const uint uStart = Writer.Length();
		RdpWriter Piece(this->pPacket + uStart, PACKET_BUFFER - uStart);
		BeginPiece(&Piece, this->uChannel, this->uTextTotal, (bFirst ? PIECE_FIRST : 0) | ((uUnits == this->uUnitsLeft) ? PIECE_LAST : 0)
			| (this->bShow ? PIECE_SHOW : 0));
		if(bFirst)
		{
			Piece.Word(CLIP_DATA);
			Piece.Word(ANSWER_GOOD);
			Piece.Dword(this->uTextTotal - CLIPBOARD_HEADER);
			bFirst = false;
		}
		for(uint uUnit = 0; uUnit < uUnits; )
		{
			ushort uNext[2];
			uint uCount = 1;
			if(this->bUnitKept)
			{
				uNext[0] = this->uUnitKept;
				this->bUnitKept = false;
			}
			else{
				uCount = this->NextUnits(uNext);
			}
			Piece.Word(uNext[0]);
			uUnit++;
			if(uCount == 2 && uUnit < uUnits)
			{
				Piece.Word(uNext[1]);
				uUnit++;
			}
			else if(uCount == 2)
			{
				this->uUnitKept = uNext[1];
				this->bUnitKept = true;
			}
		}
		RdpTransport::EndData(&Piece);
		Writer.Skip(Piece.Length());
		this->uUnitsLeft -= uUnits;
	}
	if(!this->uUnitsLeft)
	{
		this->EndText();
	}
	return this->pTransport->Send(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpClipboard::Receive(RdpReader *pIn)
{
	const uint uTotal = pIn->Dword();
	const uint uPieceFlags = pIn->Dword();
	if(!this->uChannel || pIn->Failed() || (uPieceFlags & PIECE_COMPRESSED))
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
		if(this->uType == CLIP_DATA)
		{
			this->ReadText(&Part);
		}
		else if(this->Body.Length() < MAX_BODY)
		{
			const uint uBytes = Part.Left();
			this->Body.Add((const char *)Part.Bytes(uBytes), uBytes);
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
	this->bTextEnd = this->uType == CLIP_DATA && !this->bAsked; //Nobody has asked for it.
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
			this->bLongNames = (Reader.Dword() & CLIPBOARD_LONG_NAMES) != 0;
			break;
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
			if(Reader.Dword() != FORMAT_UNICODE)
			{
				this->Queue(CLIP_DATA, ANSWER_FAILED, NULL);
				break;
			}
			this->StartText();
			break;
		case CLIP_DATA:
			this->HandleText();
			break;
	}
}

//Somebody has copied something at the client.
void RdpClipboard::HandleFormats(void)
{
	bool bHasText = false;
	RdpReader Reader((const byte *)this->Body.Text(), this->Body.Length());
	while(!bHasText && Reader.Left() >= 4)
	{
		bHasText = Reader.Dword() == FORMAT_UNICODE;
		if(!this->bLongNames)
		{
			Reader.Skip(FORMAT_SHORT_NAME);
			continue;
		}
		while(Reader.Left() && Reader.Word())
		{
			//The name.
		}
	}
	this->Queue(CLIP_FORMATS_ANSWER, ANSWER_GOOD, NULL);

	if(!this->bGreeted)
	{
		//The text of the client goes first. Without one, it gets the one from here.
		this->bGreeted = true;
		this->uSeen = Clipboard::Changes();
		if(!bHasText)
		{
			this->uTellAgain = TRY_TIMES;
			this->uTellAt = GetTickCount() | 1;
		}
	}
	if(!bHasText)
	{
		return; //A picture or files. The text in TediOS stays.
	}
	this->uTellAt = 0;
	this->uAskLeft = TRY_TIMES;
	if(this->bAsked && GetTickCount() - this->uAskedAt < ANSWER_TIME)
	{
		this->bAskAgain = true; //One at a time.
		return;
	}
	this->AskForText();
}

void RdpClipboard::HandleText(void)
{
	if(!this->bAsked)
	{
		return;
	}
	this->bAsked = false;
	if(this->bAskAgain)
	{
		this->Body.Clear();
		this->AskForText();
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
	char *pOld = this->Body.Take(); //A long text would stay in memory.
	free(pOld);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
