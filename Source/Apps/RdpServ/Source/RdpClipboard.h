////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPCLIPBOARD_H_
#define _RDPSERV_RDPCLIPBOARD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The clipboard of the client and that of TediOS as one, for text and files: the channel "cliprdr" of the document MS-RDPECLIP.

    Each side tells the other one that something was copied, and in which formats. The other one then asks for it. Windows does that when somebody pastes.
        TediOS does it at once, because its clipboard always has the text itself, or the paths of the files. What is in the files comes when they are
        pasted, see RdpFilesIn.h and RdpFilesOut.h.
    A text can be long, so it is converted while it arrives.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/Text/TextBuffer.h"
#include "RdpChannel.h"
#include "RdpFilesIn.h"
#include "RdpFilesOut.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CLIPBOARD_CHANNEL		"cliprdr"	//Its name.
#define CLIPBOARD_HEADER		8			//Bytes, of each message.
#define FILEIN_LISTS			2			//The last one can still be pasting.

class RdpClipboard {
public:
	RdpClipboard(RdpTransport *pTransport);
	~RdpClipboard(void);

	bool Start(uint uChannel, bool bShow, const RDPTIMEZONE *pNewZone);	//When somebody has logged in, not before. False without memory.
	void Stop(void);								//The files of the client are gone from here. After the drives of the client.
	void Receive(RdpReader *pIn);					//A piece of a message from the client.
	bool Update(void);								//Sends what there is, but not too much. False if the client has gone.

	bool HasMore(void) const { return this->Channel.HasMore(); }	//Update() did not send all.
	bool IsBusy(void) const { return this->bWasBusy; }	//With files, or it was a moment ago.
	const char *TakeProblem(void);					//Something for the log, or NULL.

private:
	void Tell(uint uMessage, uint uMessageFlags, const RdpWriter *pBody);
	void TellLock(uint uMessage, uint uNumber);
	void Ask(void);
	void CheckOwn(void);
	uint NextUnits(ushort *pOut);
	void SendText(void);

	void ReadHeader(void);
	void ReadText(RdpReader *pIn);
	void FinishMessage(void);
	void HandleFormats(void);
	void HandleData(void);
	void HandleText(void);
	void HandleFiles(void);
	void HandleFile(RdpReader *pIn);
	void DropFiles(uint uPlace);

	RdpChannel Channel;
	const RDPTIMEZONE *pZone;
	bool bLongNames;			//Of formats. Both sides have to know them.
	bool bCanFiles;				//The client can send and take what is in a file.
	bool bCanLock;				//	And keep files that are not in its clipboard any more.
	bool bGreeted;				//The client has told what is in its clipboard at the start.
	const char *sProblem;

	//To the client:
	uint uSeen;					//Clipboard::Changes() of the last change that the client knows, or that came from it.
	uint uTellAgain;			//How often the client can still refuse to hear of a change.
	uint uTellAt;				//When it hears of it again, 0 for not.
	RdpFilesOut Sender;
	char *pText;				//A copy of what is sent now.
	const char *pTextAt;
	const char *pTextEnd;
	bool bTextUTF8;

	//From the client:
	RdpFilesIn *pFiles[FILEIN_LISTS];	//The newest one first.
	uint uFilesChange;			//Clipboard::Changes() with the files of the client, 0 for none.
	uint uLocks;				//The number of the last one.
	uint uLock;					//The one for the files that this waits for.
	byte *pData;				//DRIVE_MAX_DATA bytes.
	uint uBusyAt;
	bool bWasBusy;
	uint uFormat;				//What to ask for: the last thing that was copied there.
	uint uAsked;				//The format that this waits for, 0 for nothing.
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
