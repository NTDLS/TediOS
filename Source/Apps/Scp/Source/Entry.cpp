////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCP_ENTRY_CPP_
#define _SCP_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Copies files from and to another system, over SSH: "scp [-r] [-p] [-P port] from... to". One side has the name of the server before a colon:
        "scp C:\Notes.txt user@host:Documents/". It uses SFTP, like the scp of OpenSSH since 9.0. See SshLogin.h for what it keeps.

    A single letter before the colon is a disk of this system. After "host:" the path is one of the server, also with a disk if that is a TediOS:
        "scp host:C:/Apps/Calc.bxe ."
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/Ssh/SshLogin.h"
#include "Copier.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where the path of a server starts, NULL if it is one of this system.
static const char *ServerPath(const char *sText)
{
	for(const char *sNext = sText; *sNext && *sNext != '/' && *sNext != '\\'; sNext++)
	{
		if(*sNext == ':')
		{
			return (sNext - sText > 1) ? sNext + 1 : NULL;
		}
	}
	return NULL;
}

//"host:" is the directory where the server starts, and so is "~".
static bool ParseServer(const char *sText, SSHTARGET *pTarget, const char **pPath)
{
	char sServer[SSH_MAX_HOST + 130];
	*pPath = ServerPath(sText);
	const uint uLength = (uint)(*pPath - sText) - 1;
	if(uLength >= sizeof(sServer))
	{
		return false;
	}
	memcpy(sServer, sText, uLength);
	sServer[uLength] = '\0';
	if((*pPath)[0] == '~' && ((*pPath)[1] == '/' || !(*pPath)[1]))
	{
		*pPath += (*pPath)[1] ? 2 : 1;
	}
	*pPath = **pPath ? *pPath : ".";
	return SshLogin::ParseTarget(sServer, pTarget);
}

static int ShowUsage(void)
{
	printf("Usage: scp [-r] [-p] [-P port] from... to\n\n"
		"  -r        directories too, with all that is in them\n"
		"  -p        the copies keep the time when the files were changed\n"
		"  -P port   if it is not 22\n\n"
		"One side is on a server, with its name and a colon before the path:\n"
		"  scp C:\\Notes.txt user@host:Documents/\n"
		"  scp -r user@host:project C:\\Temp\n"
		"  scp user@host:*.txt .\n"
		"  scp Calc.bxe user@tedios:C:/Apps/\n");
	return 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int Copy(char **sWords, uint uCount, bool bTree, bool bTimes, uint uPort)
{
	SSHTARGET Target;
	const char *sTo = sWords[uCount - 1];
	const char *sPath = NULL;
	const bool bToServer = ServerPath(sTo) != NULL;
	memset(&Target, 0, sizeof(Target));
	Target.uPort = uPort;
	for(uint uWord = 0; uWord < uCount - 1; uWord++)
	{
		if((ServerPath(sWords[uWord]) != NULL) == bToServer)
		{
			printf(bToServer ? "%s: copy it to this system first, only one side can be a server.\n" : "%s: one side has to be a server, like host:path.\n",
				sWords[uWord]);
			return 1;
		}
	}
	const char *sServer = bToServer ? sTo : sWords[0];
	if(!ParseServer(sServer, &Target, &sPath))
	{
		return ShowUsage();
	}
	const uint uServer = (uint)(ServerPath(sServer) - sServer);
	for(uint uWord = 1; uWord < uCount - 1 && !bToServer; uWord++)
	{
		if(strncmp(sWords[uWord], sServer, uServer) != 0)
		{
			printf("%s: all files have to be from the same server.\n", sWords[uWord]);
			return 1;
		}
	}

	SshClient *pClient = new SshClient(); //They are large for a stack.
	SftpClient *pFiles = new SftpClient();
	bool bGood = false;
	if(!pClient || !pFiles)
	{
		printf("There is not enough memory.\n");
	}
	else if(SshLogin::Open(pClient, &Target))
	{
		if(!pFiles->Start(pClient))
		{
			printf("%s.\n", pFiles->Error());
		}
		else{
			char sLocal[APPLICATION_MAX_PATH];
			Copier Work(pFiles, pClient, bTree, bTimes);
			const bool bSeveral = uCount > 2;
			bGood = true;
			for(uint uWord = 0; uWord < uCount - 1 && !pClient->HasEnded() && !Keyboard::KillCommand(); uWord++)
			{
				const char *sHere = bToServer ? sWords[uWord] : sTo;
				if(!FullPath(sHere, sLocal))
				{
					printf("%s: The path is too long.\n", sHere);
					bGood = false;
					continue;
				}
				if(!bToServer)
				{
					ParseServer(sWords[uWord], &Target, &sPath);
				}
				bGood = (bToServer ? Work.ToServer(sLocal, sPath, bSeveral) : Work.FromServer(sPath, sLocal, bSeveral)) && bGood;
			}
			bGood = bGood && !pClient->HasEnded() && !Keyboard::KillCommand();
		}
		pClient->Disconnect();
	}
	delete pFiles;
	delete pClient;
	return bGood ? 0 : 1;
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char **sWords = NULL;
	uint uCount = 0;
	uint uPort = SSH_DEFAULT_PORT;
	bool bTree = false;
	bool bTimes = false;
	bool bGood = true;
	char *sWord;
	Keyboard::KillCommand(false);
	SshLogin::StartLine();
	while(bGood && (sWord = TakeArgument(&sArguments)) != NULL)
	{
		if(sWord[0] != '-')
		{
			char **sMore = (char **)realloc(sWords, (uCount + 1) * sizeof(char *));
			if(!sMore)
			{
				printf("There is not enough memory.\n");
				return 1;
			}
			sWords = sMore;
			sWords[uCount++] = sWord;
			continue;
		}
		if(strcmp(sWord, "-P") == 0)
		{
			char *sPort = TakeArgument(&sArguments);
			uPort = (sPort && IsNumeric(sPort)) ? atoi(sPort) : 0;
			bGood = uPort > 0 && uPort < 65536;
			free(sPort);
		}
		else{
			for(const char *sLetter = sWord + 1; *sLetter; sLetter++) //-rp is both.
			{
				bTree = bTree || *sLetter == 'r';
				bTimes = bTimes || *sLetter == 'p';
				bGood = bGood && (*sLetter == 'r' || *sLetter == 'p');
			}
			bGood = bGood && sWord[1];
		}
		free(sWord);
	}
	const int iExitCode = (bGood && uCount >= 2) ? Copy(sWords, uCount, bTree, bTimes, uPort) : ShowUsage();
	for(uint uWord = 0; uWord < uCount; uWord++)
	{
		free(sWords[uWord]);
	}
	free(sWords);
	return iExitCode;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
