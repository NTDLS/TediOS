////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPCLIPBOARD_H_
#define _RDPSERV_RDPCLIPBOARD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The clipboard of the client and that of TediOS as one, for text: the channel "cliprdr" of the document MS-RDPECLIP.

    Each side tells the other one that something was copied, and in which formats. The other one then asks for the text. Windows does that when somebody
        pastes. TediOS does it at once, because its clipboard always has the text itself.
    Text can be long. It is converted while it arrives, and sent in pieces, between the pictures.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/Text/TextBuffer.h"
#include "RdpTransport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CLIPBOARD_CHANNEL		"cliprdr"	//Its name.
#define CLIPBOARD_HEADER		8			//Bytes, of each message.
#define CLIPBOARD_SMALL			48			//The largest message that is no text, with the header.
#define CLIPBOARD_WAITING		16

class RdpClipboard {
public:
	RdpClipboard(RdpTransport *pNewTransport);
	~RdpClipboard(void);

	bool Start(uint uNewChannel, bool bNewShow);	//When somebody has logged in, not before. False without memory.
	void Receive(RdpReader *pIn);					//A piece of a message from the client.
	bool Update(void);								//Sends what there is, but not too much. False if the client has gone.

	bool HasMore(void) const { return this->uUnitsLeft > 0; }	//Update() did not send all.
	const char *TakeProblem(void);					//Something for the log, or NULL.

private:
	typedef struct _tag_Small_Message {
		byte Data[CLIPBOARD_SMALL];
		uint uBytes;
	} SMALLMESSAGE;

	void Queue(uint uType, uint uFlags, const RdpWriter *pBody);
	void AskForText(void);
	void CheckOwn(void);
	bool SendWaiting(void);
	bool SendText(void);
	uint NextUnits(ushort *pOut);
	void StartText(void);
	void EndText(void);

	void ReadHeader(void);
	void ReadText(RdpReader *pIn);
	void FinishMessage(void);
	void HandleFormats(void);
	void HandleText(void);

	RdpTransport *pTransport;
	uint uChannel;				//0 until Start().
	bool bShow;					//The client wants to see the pieces of a message, and not all of it at once.
	bool bLongNames;			//Of formats. Both sides have to know them.
	bool bGreeted;				//The client has told what is in its clipboard at the start.
	const char *sProblem;

	//To the client:
	uint uSeen;					//Clipboard::Changes() of the last change that the client knows, or that came from it.
	uint uTellAgain;			//How often the client can still refuse to hear of a change.
	uint uTellAt;				//When it hears of it again, 0 for not.
	SMALLMESSAGE Waiting[CLIPBOARD_WAITING];
	uint uWaiting;
	byte *pPacket;
	char *pText;				//A copy of what is sent now.
	const char *pTextAt;
	const char *pTextEnd;
	bool bTextUTF8;
	uint uUnitsLeft;			//Two bytes each, with a null at the end.
	uint uTextTotal;			//Bytes of the message.
	bool bTextStart;			//Nothing of it was sent yet.
	ushort uUnitKept;			//The second one of two, that did not fit.
	bool bUnitKept;

	//From the client:
	bool bAsked;				//For its text.
	bool bAskAgain;				//It has something newer already.
	uint uAskedAt;
	uint uAskLeft;				//How often it can still say that it does not work.
	uint uAskAt;				//When to try it again, 0 for not.
	bool bMessage;				//One has started.
	byte Header[CLIPBOARD_HEADER];
	uint uHeader;
	uint uType;
	uint uFlags;
	uint uLeft;					//Bytes of it that have not come yet.
	TextBuffer Body;			//The text, ready for TediOS, or what else is in the message.
	uint uUnit;					//A part of a character: the first byte, and the first of two units.
	bool bHalf;
	uint uHighUnit;
	bool bReturn;				//A '\r' has come. It counts when no '\n' follows.
	bool bTextEnd;				//Its null has come.
	bool bTooLong;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
