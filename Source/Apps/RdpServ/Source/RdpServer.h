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
	const Preferences *Prefs(void) const { return &this->UserPrefs; }
	const Font *TextFont(void) const { return this->pFont; }
	const Font *LargeFont(void) const { return this->pLargeFont; }
	ServicePassword *Password(void) { return this->pPassword; }
	bool Stopping(void) const { return this->bStopping; }
	void Log(const char *sText);
	void LoggedIn(RdpSession *pSession);	//The one that was logged in ends.
	void LoggedOut(RdpSession *pSession);	//Also if it never was.

private:
	void Reap(void);		//Frees the sessions that ended, and ends those that are stuck.
	void EndAll(void);

	const RdpSettings *pSettings;
	const TlsCertificate *pCertificate;
	Preferences UserPrefs;	//Read at the start: the fonts, the theme, and how the time is displayed.
	const Font *pFont;
	const Font *pLargeFont;
	TcpListener Listener;
	RdpSession *pSessions[RDP_MAX_CLIENTS];	//NULL where there is none.
	Mutex ActiveLock;
	RdpSession *pActive;	//That is logged in.
	volatile bool bStopping;
	ServiceLog *pLog;
	ServicePassword *pPassword;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
