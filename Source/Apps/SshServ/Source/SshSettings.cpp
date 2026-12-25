////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHSETTINGS_CPP_
#define _SSHSERV_SSHSETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SshSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/Text.h"
#include "../../../Common/Ssh/SshKeys.h"
#include "SshSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SETTINGS_FILE	"Settings.yaml"
#define HOST_KEY_FILE	"HostKey.yaml"
#define PUBLIC_FILE		"HostKey.pub"
#define KEYS_FILE		"authorized_keys"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SshSettings::SshSettings(void)
{
	this->uPort = SSH_DEFAULT_PORT;
	this->uMaxClients = SSH_DEFAULT_CLIENTS;
	this->uLoginTime = SSH_DEFAULT_LOGIN * 1000;
	this->bPasswordLogin = true;
	this->bKeyLogin = true;
	this->bLog = true;
	this->bLogFile = true;
	memset(this->Key, 0, sizeof(this->Key));
}

SshSettings::~SshSettings(void)
{
	WipeBytes(this->Key, sizeof(this->Key));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Without the file it stays empty, and everything has its default. False after displaying what is wrong in it.
static bool LoadData(DataDocument *pData, const char *sFile)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(SSH_NAME, sFile, sPath);
	if(!pData->Load(sPath) && pData->Error() != DATA_ERROR_FILE)
	{
		printf("%s, line %u: %s\n", sPath, pData->ErrorLine(), pData->ErrorText());
		return false;
	}
	return true;
}

bool SshSettings::Load(void)
{
	DataDocument Data;
	if(!LoadData(&Data, SETTINGS_FILE))
	{
		return false;
	}
	const int iPort = Data.GetInt("port", SSH_DEFAULT_PORT);
	const int iClients = Data.GetInt("maxClients", SSH_DEFAULT_CLIENTS);
	const int iLogin = Data.GetInt("loginSeconds", SSH_DEFAULT_LOGIN);
	if(iPort < 1 || iPort > 65535 || iClients < 1 || iClients > SSH_MAX_CLIENTS || iLogin < 5 || iLogin > 3600)
	{
		printf(SETTINGS_FILE ": port is 1 to 65535, maxClients 1 to %u, and loginSeconds 5 to 3600.\n", SSH_MAX_CLIENTS);
		return false;
	}
	this->uPort = iPort;
	this->uMaxClients = iClients;
	this->uLoginTime = iLogin * 1000;
	this->bPasswordLogin = Data.GetBool("passwordLogin", true);
	this->bKeyLogin = Data.GetBool("keyLogin", true);
	this->bLog = Data.GetBool("log", true);
	this->bLogFile = Data.GetBool("logFile", true);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SshSettings::LoadHostKey(void)
{
	bool bMade;
	if(!SshKeys::LoadOrMake(SSH_NAME, HOST_KEY_FILE, PUBLIC_FILE,
		"The secret key by which clients know this system again. Who has it can pretend to be this system.", "TediOS", this->Key, &bMade))
	{
		return false;
	}
	if(bMade)
	{
		printf("A new host key was made.\n");
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Takes the next key from the text of authorized_keys, and what is after it on its line. False after the last. A line that is empty, starts with #, or
//	has a key of another kind is skipped.
static bool NextKey(const char **pText, byte *pKey, const char **pName, uint *pNameLength)
{
	const char *sLine = *pText;
	while(*sLine)
	{
		uint uLength = 0;
		uint uAfter;
		while(sLine[uLength] && sLine[uLength] != '\r' && sLine[uLength] != '\n')
		{
			uLength++;
		}
		const char *sNext = sLine + uLength;
		while(*sNext == '\r' || *sNext == '\n')
		{
			sNext++;
		}
		if(SshKeys::ReadLine(sLine, uLength, pKey, &uAfter))
		{
			*pName = sLine + uAfter;
			*pNameLength = uLength - uAfter;
			*pText = sNext;
			return true;
		}
		sLine = sNext;
	}
	return false;
}

bool SshSettings::HasKeys(void)
{
	char *pKeys = SshKeys::ReadText(SSH_NAME, KEYS_FILE);
	const char *sText = pKeys;
	const char *sName;
	uint uName;
	byte Found[ED25519_PUBLIC_KEY];
	const bool bAny = pKeys && NextKey(&sText, Found, &sName, &uName);
	free(pKeys);
	return bAny;
}

bool SshSettings::IsAuthorized(const byte *pPublicKey, char *sName, uint uMaxName)
{
	byte Found[ED25519_PUBLIC_KEY];
	char *pKeys = SshKeys::ReadText(SSH_NAME, KEYS_FILE);
	const char *sText = pKeys;
	const char *sFound;
	uint uFound;
	bool bFound = false;
	while(pKeys && !bFound && NextKey(&sText, Found, &sFound, &uFound))
	{
		bFound = SameBytes(Found, pPublicKey, sizeof(Found));
	}
	if(bFound)
	{
		const uint uCopy = (uFound < uMaxName) ? uFound : uMaxName - 1;
		memcpy(sName, sFound, uCopy);
		sName[uCopy] = '\0';
	}
	free(pKeys);
	return bFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
