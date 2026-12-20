////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_ENTRY_CPP_
#define _SSHSERV_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SSHSERV: an SSH server, to use this system from another one with any SSH client, like the ssh of Windows.
        SshServ                     runs the server until CTRL+C. To have it in the background: "start sshserv", also in
                                    AUTOEXEC.BAT.
        SshServ password            asks for the password that clients need, and stores it.
        SshServ password <text>     stores this one, for a startup file.

    What it keeps is in AppData\SshServ, see SshSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "SshServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KEY_INTERVAL	20	//Milliseconds

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Displays a star for each character. False if CTRL+C came, or it was too long.
static bool AskPassword(const char *sQuestion, char *sOut, uint uMaxSize)
{
	uint uLength = 0;
	printf("%s", sQuestion);
	for(;;)
	{
		KEYPRESS Key;
		while(!Keyboard::TryGetKey(&Key) && Sleep(KEY_INTERVAL)); //Sleep() ends at CTRL+C, GetKey() would not.
		if(Keyboard::KillCommand() || uLength + 1 == uMaxSize)
		{
			printf("\n");
			return false;
		}
		if(Key.uKey == KEY_RETURN)
		{
			printf("\n");
			sOut[uLength] = '\0';
			return true;
		}
		if(Key.uKey == KEY_BACKSPACE)
		{
			if(uLength)
			{
				uLength--;
				printf("\b \b");
			}
		}
		else if(Key.cCharacter >= ' ')
		{
			sOut[uLength++] = (char)Key.cCharacter;
			printf("*");
		}
	}
}

//sPassword can be empty, then it asks.
static int ChangePassword(const char *sPassword)
{
	char sFirst[SSH_MAX_PASSWORD + 1];
	char sSecond[SSH_MAX_PASSWORD + 1];
	if(!*sPassword)
	{
		if(!AskPassword("New password: ", sFirst, sizeof(sFirst)) || !AskPassword("Once more:    ", sSecond, sizeof(sSecond)))
		{
			printf("It was not changed.\n");
			return 1;
		}
		if(strcmp(sFirst, sSecond) != 0)
		{
			printf("They are not the same. It was not changed.\n");
			return 1;
		}
		sPassword = sFirst;
	}
	if(strlen(sPassword) < SSH_MIN_PASSWORD || strlen(sPassword) > SSH_MAX_PASSWORD)
	{
		printf("A password has %u to %u characters. It was not changed.\n", SSH_MIN_PASSWORD, SSH_MAX_PASSWORD);
		return 1;
	}
	if(!SshSettings::SetPassword(sPassword))
	{
		printf("It could not be written to AppData\\" SSH_NAME ": %s\n", FileSystem::LastErrorText());
		return 1;
	}
	printf("The password was changed.\n");
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int RunServer(void)
{
	SshSettings Settings;
	if(!Settings.Load())
	{
		return 1;
	}
	if(!(Settings.bPasswordLogin && SshSettings::HasPassword()) && !(Settings.bKeyLogin && SshSettings::HasKeys()))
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
		SshSettings::GetFingerprint(Settings.PublicKey(), sFingerprint);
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
	return ChangePassword(sArguments);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
