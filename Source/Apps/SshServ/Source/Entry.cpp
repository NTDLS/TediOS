////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_ENTRY_CPP_
#define _SSHSERV_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SSHSERV: an SSH server, to use this system from another one with any SSH client, like the ssh of Windows.
        SshServ                     runs the server until CTRL+C. To have it in the background: "start sshserv", or always, by
                                    enabling it in the application Startup.
        SshServ password            asks for the password that clients need, and stores it.
        SshServ password <text>     stores this one, for a startup file.

    What it keeps is in AppData\SshServ, see SshSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Ssh/SshKeys.h"
#include "SshServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int RunServer(void)
{
	SshSettings Settings;
	if(!Settings.Load())
	{
		return 1;
	}
	if(!(Settings.bPasswordLogin && ServicePassword(SSH_NAME).IsSet()) && !(Settings.bKeyLogin && SshSettings::HasKeys()))
	{
		printf("Nobody could log in. Choose a password first:\n\n    sshserv password\n\n"
			"Or put the public key of the client, a line with ssh-ed25519, in AppData\\" SSH_NAME "\\authorized_keys.\n");
		return 1;
	}
	SYSNETINFO Info;
	if(!Settings.LoadHostKey() || !Network::WaitForAddress(&Info))
	{
		return 1;
	}

	SshServer *pServer = new SshServer(&Settings);
	const bool bStarted = pServer->Start();
	if(bStarted)
	{
		char sIp[IP_TEXT_SIZE];
		char sFingerprint[SSH_FINGERPRINT_SIZE];
		Network::FormatIp(Info.uIp, sIp);
		SshKeys::GetFingerprint(Settings.PublicKey(), sFingerprint);
		printf("\nSSHSERV on %s port %u. CTRL+C stops.\nKey: %s\n\n", sIp, Settings.uPort, sFingerprint);
		pServer->Run();
		printf("Stopped.\n");
	}
	else{
		printf("Port %u is in use.\n", Settings.uPort);
	}
	delete pServer;
	return bStarted ? 0 : 1;
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[16];
	printf("\n");
	if(!NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		return RunServer();
	}
	if(strcmpi(sWord, "password") != 0)
	{
		printf("Usage: SSHSERV                  runs the server\n"
			"       SSHSERV password         asks for the password that clients need\n"
			"       SSHSERV password <text>  sets it\n");
		return 1;
	}
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	return ServicePassword(SSH_NAME).Change(sArguments);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
