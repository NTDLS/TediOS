////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SSHLOGIN_H_
#define _SSH_SSHLOGIN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What ssh and scp do until they are logged in, with the questions to the user: which server it is, whether its key is the right one, and who logs in.

    AppData\Ssh has what both of them need:
        known_hosts     The keys of the servers, as in the files of OpenSSH: "name ssh-ed25519 AAAA...", or "[name]:port ssh-ed25519 AAAA...".
        Key.yaml        The secret key of the user, to log in without a password. Only there after "ssh -k".
        Key.pub         Its public half, for the file authorized_keys of a server.

    Who can read the traffic of a network can also answer instead of the server. The key of the server shows that: the first time only the user can
        know if it is the right one, and later it has to be the same. If it is not, there is no connection.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SshClient.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SSH_USER_DIRECTORY		"Ssh"		//In AppData.
#define SSH_MAX_HOST			256

typedef struct _tag_Ssh_Target {
	char sUser[128];			//"" if it was not given.
	char sHost[SSH_MAX_HOST];
	uint uPort;
} SSHTARGET;

namespace SshLogin {
	void StartLine(void);									//Text goes to a new line, not after the command that the user typed.
	bool ParseTarget(const char *sText, SSHTARGET *pOut);	//"[user@]host". Does not change the port. False if it is not valid.

	//Connects, checks the server and logs in. False after displaying why not.
	bool Open(SshClient *pClient, SSHTARGET *pTarget);

	bool ShowKey(void);										//Displays the public key of the user, and makes one if there is none.
	bool Forget(const SSHTARGET *pTarget);					//Removes the keys of a server from known_hosts. False after displaying why not.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
