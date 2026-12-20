////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHSERVER_H_
#define _SSHSERV_SSHSERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The SSH server: waits for connections, and gives each one a SshSession on a thread of its own. It also keeps what they share:
        the log, and from where wrong passwords came.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/ServiceLog/ServiceLog.h"
#include "SshSession.h"
#include "SshSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define GUESS_ADDRESSES		64		//That gave a wrong password last. A new one takes the place of the oldest.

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
	bool CheckPassword(uint uIp, const char *sPassword);	//Waits longer after each wrong one from the same address.

private:
	struct GUESSES {
		uint uIp;
		uint uCount;
		uint uLast;		//When, see GetTickCount().
	};

	void Reap(bool bWait);	//Frees the sessions that ended. With bWait, all of them.
	GUESSES *FindGuesses(uint uIp, bool bAdd);

	const SshSettings *pSettings;
	TcpListener Listener;
	SshSession **pSessions;	//uMaxClients of them, NULL where there is none.
	volatile bool bStopping;
	ServiceLog *pLog;

	Mutex GuessLock;
	GUESSES Guesses[GUESS_ADDRESSES];
	Mutex HashLock;			//One password at a time: else many clients together could keep all CPUs busy.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
