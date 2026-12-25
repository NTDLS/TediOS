////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHSESSION_H_
#define _SSHSERV_SSHSESSION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The connection of one client, on a thread of its own: it logs in, and then opens channels for what it wants to run.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SshChannel.h"
#include "../../../Common/Ssh/SshTransport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SESSION_CHANNELS	8		//Of one connection, at the same time.
#define SESSION_NAME		64

class SshServer;

class SshSession {
public:
	SshSession(void);
	~SshSession(void);

	void Log(const char *sFormat, ...);	//With the address of the client before it.

	SshTransport Transport;

private:
	friend class SshServer;

	static int ThreadProc(void *pArgument);
	void Run(void);
	bool Login(void);
	bool TryPassword(SshReader *pReader);
	bool TryKey(SshReader *pReader, bool *pAnswered);
	void Serve(void);
	void OpenChannel(SshReader *pReader);
	void CloseChannels(void);

	SshServer *pServer;
	uint uIp;
	char sPeer[32];
	char sUser[SESSION_NAME];		//What the client calls itself. TediOS has no users, so every name is the same.
	SshChannel *Channels[SESSION_CHANNELS];	//By number, NULL where there is none.

	uint uThread;
	volatile uint uFinished;		//The thread has ended, or is about to.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
