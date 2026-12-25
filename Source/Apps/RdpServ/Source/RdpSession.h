////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPSESSION_H_
#define _RDPSERV_RDPSESSION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The connection of one client, on a thread of its own: it logs in, and then gets the picture and sends its keys and its mouse.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "LoginScreen.h"
#include "RdpHandshake.h"
#include "RdpInput.h"
#include "RdpTransport.h"
#include "Surface.h"
#include "TestPicture.h"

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
	bool TryPassword(const char *sPassword);
	void DrawLogin(void);

	void BeginShare(RdpWriter *pWriter, uint uType);			//A "Share Data" message.
	bool SendShare(RdpWriter *pWriter);
	bool SendPicture(void);
	void Goodbye(uint uReason);

	RdpServer *pServer;
	uint uIp;
	char sPeer[32];
	RDPCLIENT Client;

	Surface Picture;
	RdpInput Input;
	LoginScreen Login;
	TestPicture Test;
	const Font *pFont;
	const Font *pLargeFont;
	byte *pPacket;					//For the picture, PICTURE_BUFFER bytes.
	bool bFastPicture;				//The client takes fast packets.
	bool bReady;					//It has said everything, and wants the picture.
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
