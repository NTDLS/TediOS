////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPSESSION_H_
#define _RDPSERV_RDPSESSION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The connection of one client, on a thread of its own: it logs in, and then gets the picture and sends its keys and its mouse.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "LoginScreen.h"
#include "RdpClipboard.h"
#include "RdpHandshake.h"
#include "RdpInput.h"
#include "RdpTransport.h"
#include "Surface.h"
#include "TextView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RdpServer;

class RdpSession {
public:
	RdpSession(void);
	~RdpSession(void);

	void Log(const char *sFormat, ...);	//With the address of the client before it.
	void Replace(void);					//Another client has logged in: this one ends.
	bool IsStuck(void) const;			//It should have ended, but waits for a client that does not take what is sent.

	RdpTransport Transport;

private:
	friend class RdpServer;

	static int ThreadProc(void *pArgument);
	void Run(void);
	void Serve(void);

	bool HandlePacket(uint uKind, RdpReader *pIn, byte uFirst);	//False if the connection ends.
	bool HandleData(RdpReader *pIn);
	void ReadAnswer(RdpReader *pIn);
	bool FinishStart(void);
	bool HandleInput(void);
	void SendInput(void);
	bool UpdateScreen(void);
	bool UpdateClipboard(void);
	bool Resize(uint uWidth, uint uHeight);
	bool SendPointer(bool bShow);
	bool TryPassword(const char *sPassword);
	void DrawLogin(void);

	void BeginShare(RdpWriter *pWriter, uint uType);			//A "Share Data" message.
	bool SendShare(RdpWriter *pWriter);
	bool SendPicture(bool bAll);
	void Goodbye(uint uReason);

	RdpServer *pServer;
	uint uIp;
	char sPeer[32];
	RDPCLIENT Client;

	Surface Picture;
	RdpInput Input;
	RdpClipboard Clip;
	LoginScreen Login;
	TextView Text;
	ushort *pText;					//Of the screen in text mode, SCREEN_TEXT_BYTES.
	bool bTextMode;
	const Font *pFont;
	const Font *pLargeFont;
	byte *pPacket;					//For the picture, PICTURE_BUFFER bytes.
	bool bFastPicture;				//The client takes fast packets.
	bool bReady;					//It has said everything, and wants the picture. Not while the size changes.
	bool bPointer;					//The client displays its pointer.
	bool bMore;						//Not all of the picture was sent.
	INPUTEVENT Pending;				//The system has no room for it yet.
	bool bPending;
	uint uPendingSince;
	bool bHidden;					//Its window is minimized.
	bool bLoggedIn;
	uint uWrong;					//Passwords

	uint uThread;
	uint uStarted;
	volatile uint uReplacedAt;
	volatile uint uReplaced;
	volatile uint uFinished;		//The thread has ended, or is about to.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
