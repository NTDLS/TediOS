////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPSERVER_H_
#define _RDPSERV_RDPSERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Remote Desktop server: waits for connections, and gives each one a RdpSession on a thread of its own. Several can connect, but only
        one can be logged in: the next one that logs in takes its place, like with Windows.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/Fonts/Font.h"
#include "../../../Common/ServiceLog/ServiceLog.h"
#include "../../../Common/ServiceLogin/ServicePassword.h"
#include "../../../Common/Tls/TlsCertificate.h"
#include "RdpSession.h"
#include "RdpSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RDP_MAX_CLIENTS		4		//With those that have not logged in yet.

class RdpServer {
public:
	RdpServer(const RdpSettings *pSettings, const TlsCertificate *pCertificate);
	~RdpServer(void);

	bool Start(void);	//False after displaying what is wrong.
	void Run(void);		//Until CTRL+C.

	//For the sessions:
	const RdpSettings *Settings(void) const { return this->pSettings; }
	const TlsCertificate *Certificate(void) const { return this->pCertificate; }
	const Font *TextFont(void) const { return this->pFont; }
	const Font *LargeFont(void) const { return this->pLargeFont; }
	ServicePassword *Password(void) { return this->pPassword; }
	bool Stopping(void) const { return this->bStopping; }
	void Log(const char *sText);
	//The one that was logged in ends. The size is the one for the desktop, 0 to leave it alone. False if the screen is not available.
	bool LoggedIn(RdpSession *pSession, uint uWidth, uint uHeight);
	void StartSound(const RdpSession *pSession);	//Reading it gives nothing if another application has it.
	uint ReadSound(const RdpSession *pSession, short *pOut, uint uFrames);
	void SetScreenSize(const RdpSession *pSession, uint uWidth, uint uHeight);
	//The screen of the system, for the one that is logged in. See RemoteScreen.h.
	bool ReadScreen(const RdpSession *pSession, SYSSCREENSTATE *pOut, uint *pPixels, uint uWidth, uint uHeight, ushort *pText);
	bool SendInput(const RdpSession *pSession, const SCREENINPUT *pIn, bool bForce);
	void LoggedOut(RdpSession *pSession);	//Also if it never was.
	//Only one can have drives. A new one waits until those of the last one are gone, so that it gets the same letters.
	bool TakeDrives(const RdpSession *pSession);
	void ReleaseDrives(const RdpSession *pSession);

private:
	void Reap(void);		//Frees the sessions that ended, and ends those that are stuck.
	void EndAll(void);
	void StartDesktop(void);
	uint uDesktopId;		//The process that StartDesktop() has started. It is not a desktop at once.

	const RdpSettings *pSettings;
	const TlsCertificate *pCertificate;
	Preferences UserPrefs;	//Read at the start: the fonts and the theme.
	const Font *pFont;
	const Font *pLargeFont;
	TcpListener Listener;
	RdpSession *pSessions[RDP_MAX_CLIENTS];	//NULL where there is none.
	Mutex ActiveLock;
	RdpSession *pActive;	//That is logged in.
	const RdpSession *pWithDrives;
	volatile bool bStopping;
	ServiceLog *pLog;
	ServicePassword *pPassword;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
