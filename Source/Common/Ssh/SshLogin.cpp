////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SSHLOGIN_CPP_
#define _SSH_SSHLOGIN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SshLogin.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "SshKeys.h"
#include "SshLogin.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KNOWN_FILE		"known_hosts"
#define KEY_FILE		"Key.yaml"
#define PUBLIC_FILE		"Key.pub"

#define MAX_TRIES		3			//Of a password.
#define PASSWORD_SIZE	256
#define KEY_INTERVAL	10			//Milliseconds
#define NAME_SIZE		(SSH_MAX_HOST + 16)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Questions:

//Reads a line. What is typed is only displayed with bShow. False if CTRL+C came, or nobody can see the question.
static bool AskLine(const char *sQuestion, bool bShow, char *sOut, uint uMaxSize)
{
	uint uLength = 0;
	sOut[0] = '\0';
	if(IsOutputPiped())
	{
		printf("This needs an answer to \"%s\", which can not be asked while the text goes to a file or another application.\n", sQuestion);
		return false;
	}
	printf("%s", sQuestion);
	for(;;)
	{
		KEYPRESS Key;
		while(!Keyboard::TryGetKey(&Key) && Sleep(KEY_INTERVAL)); //Sleep() ends at CTRL+C, GetKey() would not.
		if(Keyboard::KillCommand())
		{
			WipeBytes(sOut, uMaxSize);
			printf("\n");
			return false;
		}
		if(Key.uKey == KEY_RETURN || Key.cCharacter == '\r')
		{
			printf("\n");
			return true;
		}
		if(Key.cCharacter == '\b')
		{
			if(uLength > 0)
			{
				sOut[--uLength] = '\0';
				printf("%s", bShow ? "\b \b" : "");
			}
		}
		else if((uchar)Key.cCharacter >= ' ' && uLength < uMaxSize - 1)
		{
			sOut[uLength++] = Key.cCharacter;
			sOut[uLength] = '\0';
			if(bShow)
			{
				Console::PutCh(Key.cCharacter);
			}
		}
	}
}

//Text of the server, without what could change the screen in another way than text does.
static void ShowText(const char *sText)
{
	for(; *sText; sText++)
	{
		if(*sText == '\n' || *sText == '\t' || (uchar)*sText >= ' ')
		{
			Console::PutCh(*sText);
		}
	}
}

//What the server asks and says while the user logs in.
class LoginUser : public SshUser {
public:
	virtual void OnText(const char *sText)
	{
		if(IsOutputPiped())
		{
			return; //It is not what the command wrote.
		}
		const uint uLength = strlen(sText);
		ShowText(sText);
		if(uLength && sText[uLength - 1] != '\n')
		{
			printf("\n");
		}
	}

	virtual bool OnQuestion(const char *sQuestion, bool bShow, char *sAnswer, uint uMaxSize)
	{
		char sPrintable[256];
		strncpy(sPrintable, sQuestion, sizeof(sPrintable) - 1);
		sPrintable[sizeof(sPrintable) - 1] = '\0';
		SshTransport::MakePrintable(sPrintable);
		return AskLine(sPrintable, bShow, sAnswer, uMaxSize);
	}
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Known servers:

//As it is in known_hosts. Names have no capitals there.
static void MakeName(const SSHTARGET *pTarget, char *sOut)
{
	if(pTarget->uPort == SSH_DEFAULT_PORT)
	{
		strcpy(sOut, pTarget->sHost);
	}
	else{
		snprintf(sOut, NAME_SIZE, "[%s]:%u", pTarget->sHost, pTarget->uPort);
	}
	LCase(sOut);
}

//Is the name in the first word of the line, which can have several with commas? pKey gets the key of the line, *pType is false if it has one of
//	another kind.
static bool IsLineOf(const char *sLine, uint uLength, const char *sName, byte *pKey, bool *pType)
{
	const uint uName = strlen(sName);
	uint uStart = 0;
	bool bFound = false;
	uint uAt = 0;
	for(; uAt < uLength && sLine[uAt] != ' '; uAt++)
	{
		if(sLine[uAt] == ',')
		{
			bFound = bFound || (uAt - uStart == uName && strnicmp(sLine + uStart, sName, uName) == 0);
			uStart = uAt + 1;
		}
	}
	bFound = bFound || (uAt - uStart == uName && strnicmp(sLine + uStart, sName, uName) == 0);
	uint uAfter;
	*pType = bFound && uAt < uLength && SshKeys::ReadLine(sLine + uAt + 1, uLength - uAt - 1, pKey, &uAfter);
	return bFound;
}

static uint LineLength(const char *sLine)
{
	uint uLength = 0;
	while(sLine[uLength] && sLine[uLength] != '\n')
	{
		uLength++;
	}
	return uLength;
}

//Without the carriage return, which belongs to the end of the line.
static uint TextLength(const char *sLine, uint uLength)
{
	return (uLength && sLine[uLength - 1] == '\r') ? uLength - 1 : uLength;
}

//False if there is no key of this server.
static bool FindServer(const char *sName, byte *pKey, uint *pLine)
{
	char *pText = SshKeys::ReadText(SSH_USER_DIRECTORY, KNOWN_FILE);
	bool bFound = false;
	*pLine = 0;
	for(const char *sLine = pText; sLine && *sLine && !bFound;)
	{
		const uint uLength = LineLength(sLine);
		bool bType;
		(*pLine)++;
		bFound = IsLineOf(sLine, TextLength(sLine, uLength), sName, pKey, &bType) && bType;
		sLine += uLength + (sLine[uLength] ? 1 : 0);
	}
	free(pText);
	return bFound;
}

static bool AddServer(const char *sName, const byte *pKey)
{
	char sLine[SSH_KEY_LINE];
	char *pText = SshKeys::ReadText(SSH_USER_DIRECTORY, KNOWN_FILE);
	const uint uOld = pText ? strlen(pText) : 0;
	const uint uSize = uOld + NAME_SIZE + SSH_KEY_LINE + 16;
	char *pNew = (char *)malloc(uSize);
	bool bGood = false;
	if(pNew)
	{
		SshKeys::MakeLine(pKey, sLine);
		snprintf(pNew, uSize, "%s%s%s %s\r\n", pText ? pText : "", (uOld && pText[uOld - 1] != '\n') ? "\r\n" : "", sName, sLine);
		bGood = SshKeys::WriteText(SSH_USER_DIRECTORY, KNOWN_FILE, pNew);
	}
	free(pNew);
	free(pText);
	return bGood;
}

bool SshLogin::Forget(const SSHTARGET *pTarget)
{
	char sName[NAME_SIZE];
	MakeName(pTarget, sName);
	char *pText = SshKeys::ReadText(SSH_USER_DIRECTORY, KNOWN_FILE);
	uint uFound = 0;
	char *pTo = pText;
	for(const char *sLine = pText; sLine && *sLine;)
	{
		byte Key[ED25519_PUBLIC_KEY];
		bool bType;
		const uint uLength = LineLength(sLine);
		const uint uWhole = uLength + (sLine[uLength] ? 1 : 0);
		if(IsLineOf(sLine, TextLength(sLine, uLength), sName, Key, &bType))
		{
			uFound++;
		}
		else{
			memmove(pTo, sLine, uWhole);
			pTo += uWhole;
		}
		sLine += uWhole;
	}
	if(pTo)
	{
		*pTo = '\0';
	}
	const bool bGood = uFound && SshKeys::WriteText(SSH_USER_DIRECTORY, KNOWN_FILE, pText);
	free(pText);
	if(!uFound)
	{
		printf("%s is not known.\n", sName);
	}
	else{
		printf(bGood ? "%s is forgotten.\n" : "%s could not be removed from AppData\\" SSH_USER_DIRECTORY "\\" KNOWN_FILE ".\n", sName);
	}
	return bGood;
}

//Is it the server that it was the last time? If there was none, the user has to know it.
static bool CheckServer(const SSHTARGET *pTarget, const byte *pKey)
{
	char sName[NAME_SIZE];
	char sFingerprint[SSH_FINGERPRINT_SIZE];
	byte Known[ED25519_PUBLIC_KEY];
	uint uLine;
	MakeName(pTarget, sName);
	SshKeys::GetFingerprint(pKey, sFingerprint);
	if(FindServer(sName, Known, &uLine))
	{
		if(SameBytes(Known, pKey, sizeof(Known)))
		{
			return true;
		}
		char sOld[SSH_FINGERPRINT_SIZE];
		SshKeys::GetFingerprint(Known, sOld);
		printf("WARNING: %s HAS ANOTHER KEY THAN BEFORE.\n"
			"Either the server got a new one, or somebody is between you and the server and wants to read everything.\n"
			"  Before: %s (line %u of AppData\\" SSH_USER_DIRECTORY "\\" KNOWN_FILE ")\n  Now:    %s\n"
			"There is no connection. If you know that the new key is right, \"ssh -R\" with this server forgets the old one.\n",
			sName, sOld, uLine, sFingerprint);
		return false;
	}

	if(IsOutputPiped())
	{
		printf("%s is not known yet. Connect to it once without sending the text to a file or another application.\n", sName);
		return false;
	}
	printf("%s is not known yet. The fingerprint of its key is:\n  %s\nIs that the right one? (Y/N) ", sName, sFingerprint);
	const char cAnswer = Keyboard::GetAnswer("YN");
	if(cAnswer != 'Y')
	{
		return false;
	}
	if(!AddServer(sName, pKey))
	{
		printf("The key could not be written to AppData\\" SSH_USER_DIRECTORY "\\" KNOWN_FILE ": %s\n", FileSystem::LastErrorText());
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SshLogin::StartLine(void)
{
	ushort uX, uY;
	Console::GetXY(&uX, &uY);
	if(uX > 0)
	{
		printf("\n");
	}
}

bool SshLogin::ParseTarget(const char *sText, SSHTARGET *pOut)
{
	const char *sHost = sText;
	for(const char *sNext = sText; *sNext; sNext++)
	{
		if(*sNext == '@')
		{
			sHost = sNext + 1; //The last one: a name of a user can have one too.
		}
		if((uchar)*sNext <= ' ')
		{
			return false;
		}
	}
	const uint uUser = (sHost > sText) ? (uint)(sHost - sText) - 1 : 0;
	if((sHost > sText && !uUser) || uUser >= sizeof(pOut->sUser) || !*sHost || *sHost == '-' || strlen(sHost) >= sizeof(pOut->sHost))
	{
		return false;
	}
	memcpy(pOut->sUser, sText, uUser);
	pOut->sUser[uUser] = '\0';
	strcpy(pOut->sHost, sHost);
	return true;
}

bool SshLogin::ShowKey(void)
{
	byte Key[ED25519_SECRET_KEY];
	char sLine[SSH_KEY_LINE];
	bool bMade;
	if(!SshKeys::LoadOrMake(SSH_USER_DIRECTORY, KEY_FILE, PUBLIC_FILE,
		"The secret key of ssh and scp. Who has it can log in everywhere where its public half is.", "TediOS", Key, &bMade))
	{
		return false;
	}
	SshKeys::MakeLine(SshKeys::PublicOf(Key), sLine);
	WipeBytes(Key, sizeof(Key));
	printf("%s TediOS\n", sLine);
	return true;
}

//The key first, which needs no question.
static uint TryAll(SshClient *pClient, const SSHTARGET *pTarget)
{
	byte Key[ED25519_SECRET_KEY];
	uint uResult = SSH_LOGIN_FAILED;
	if(pClient->CanUse("publickey") && SshKeys::Load(SSH_USER_DIRECTORY, KEY_FILE, Key))
	{
		uResult = pClient->TryKey(Key);
		WipeBytes(Key, sizeof(Key));
	}
	for(uint uTry = 0; uTry < MAX_TRIES && uResult == SSH_LOGIN_FAILED; uTry++)
	{
		if(uTry)
		{
			printf("That was not right.\n");
		}
		if(pClient->CanUse("password"))
		{
			char sQuestion[SSH_MAX_HOST + 160];
			char sPassword[PASSWORD_SIZE];
			snprintf(sQuestion, sizeof(sQuestion), "Password of %s at %s: ", pTarget->sUser, pTarget->sHost);
			if(!AskLine(sQuestion, false, sPassword, sizeof(sPassword)))
			{
				return SSH_LOGIN_ENDED;
			}
			uResult = pClient->TryPassword(sPassword);
			WipeBytes(sPassword, sizeof(sPassword));
		}
		else if(pClient->CanUse("keyboard-interactive"))
		{
			uResult = pClient->TryQuestions();
		}
		else{
			printf("%s does not let %s log in with what there is here. \"ssh -k\" gives you a key for its file authorized_keys.\n", pTarget->sHost,
				pTarget->sUser);
			return SSH_LOGIN_ENDED;
		}
	}
	if(uResult == SSH_LOGIN_FAILED)
	{
		printf("%s did not let %s log in.\n", pTarget->sHost, pTarget->sUser);
	}
	else if(uResult == SSH_LOGIN_ENDED && !Keyboard::KillCommand())
	{
		printf("%s.\n", pClient->Error());
	}
	return uResult;
}

bool SshLogin::Open(SshClient *pClient, SSHTARGET *pTarget)
{
	LoginUser User;
	if(!pClient->Connect(pTarget->sHost, pTarget->uPort))
	{
		printf("%s.\n", pClient->Error());
		return false;
	}
	if(!CheckServer(pTarget, pClient->ServerKey()))
	{
		pClient->Disconnect();
		return false;
	}
	if(!pTarget->sUser[0])
	{
		char sQuestion[SSH_MAX_HOST + 32];
		snprintf(sQuestion, sizeof(sQuestion), "User name at %s: ", pTarget->sHost);
		if(!AskLine(sQuestion, true, pTarget->sUser, sizeof(pTarget->sUser)) || !pTarget->sUser[0])
		{
			pClient->Disconnect();
			return false;
		}
	}
	uint uResult = pClient->StartLogin(pTarget->sUser, &User);
	if(uResult == SSH_LOGIN_FAILED)
	{
		uResult = TryAll(pClient, pTarget);
	}
	else if(uResult == SSH_LOGIN_ENDED)
	{
		printf("%s.\n", pClient->Error());
	}
	if(uResult != SSH_LOGIN_DONE)
	{
		pClient->Disconnect();
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
