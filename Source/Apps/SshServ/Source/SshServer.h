////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHSERVER_H_
#define _SSHSERV_SSHSERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The SSH server: waits for connections, and gives each one a SshSession on a thread of its own. It also keeps what they share:
        the log, and the password with the addresses that guessed it wrong.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/ServiceLog/ServiceLog.h"
#include "../../../Common/ServiceLogin/ServicePassword.h"
#include "SshSession.h"
#include "SshSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SshServer {
public:
	SshServer(const SshSettings *pSettings);
	~SshServer(void);

	bool Start(void);	//False if the port is in use.
	void Run(void);		//Until CTRL+C.

	//For the sessions:
	const SshSettings *Settings(void) { return this->pSettings; }
	bool Stopping(void) { return this->bStopping; }
	void Log(const char *sText);
	ServicePassword *Password(void) { return this->pPassword; }

private:
	void Reap(bool bWait);	//Frees the sessions that ended. With bWait, all of them.

	const SshSettings *pSettings;
	TcpListener Listener;
	SshSession **pSessions;	//uMaxClients of them, NULL where there is none.
	volatile bool bStopping;
	ServiceLog *pLog;
	ServicePassword *pPassword;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
