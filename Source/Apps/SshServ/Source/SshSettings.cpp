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
#include "../../../Common/Base64.h"
#include "../../../Common/Crypto/Sha256.h"
#include "../../../Common/Text/Text.h"
#include "../../../Common/TweetNaCl/Pbkdf2.h"
#include "SshPacket.h"
#include "SshSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SETTINGS_FILE	"Settings.yaml"
#define HOST_KEY_FILE	"HostKey.yaml"
#define PUBLIC_FILE		"HostKey.pub"
#define PASSWORD_FILE	"Password.yaml"
#define KEYS_FILE		"authorized_keys"

#define KEY_TYPE		"ssh-ed25519"
#define KEY_BLOB		(4 + 11 + 4 + ED25519_PUBLIC_KEY)	//The type and the key, as strings of SSH.

#define PASSWORD_ROUNDS	200000
#define MAX_ROUNDS		10000000
#define SALT_SIZE		16
#define MAX_KEYS_FILE	(256 * 1024)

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

static void ToHex(const byte *pIn, uint uBytes, char *sOut)
{
	static const char sDigits[] = "0123456789abcdef";
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		*sOut++ = sDigits[pIn[uByte] >> 4];
		*sOut++ = sDigits[pIn[uByte] & 15];
	}
	*sOut = '\0';
}

//False if it is not exactly so many bytes.
static bool FromHex(const char *sHex, byte *pOut, uint uBytes)
{
	if(!sHex || strlen(sHex) != uBytes * 2)
	{
		return false;
	}
	for(uint uDigit = 0; uDigit < uBytes * 2; uDigit++)
	{
		const char cDigit = sHex[uDigit];
		if(!isxdigit(cDigit))
		{
			return false;
		}
		const uint uValue = (cDigit <= '9') ? cDigit - '0' : (cDigit | 0x20) - 'a' + 10;
		pOut[uDigit / 2] = (byte)((uDigit % 2) ? pOut[uDigit / 2] | uValue : uValue << 4);
	}
	return true;
}

//Writes a whole file, with its directory if that is not there yet.
static bool WriteText(const char *sFile, const char *sText)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(SSH_NAME, "", sPath);
	const uint uDirectory = strlen(sPath);
	if(uDirectory && sPath[uDirectory - 1] == '\\')
	{
		sPath[uDirectory - 1] = '\0';
	}
	FileSystem::CreateDirectory(sPath); //It can exist already.
	AppSettings::GetPath(SSH_NAME, sFile, sPath);
	File Output;
	const uint uLength = strlen(sText);
	return Output.Open(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) && Output.Write(sText, uLength) == uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The type and the key, as SSH sends it and as it is in the files of OpenSSH.
static void MakeBlob(const byte *pPublicKey, byte *pOut)
{
	SshWriter Blob(pOut, KEY_BLOB);
	Blob.Text(KEY_TYPE);
	Blob.String(pPublicKey, ED25519_PUBLIC_KEY);
}

void SshSettings::GetFingerprint(const byte *pPublicKey, char *sOut)
{
	byte Blob[KEY_BLOB];
	byte Hash[SHA256_SIZE];
	MakeBlob(pPublicKey, Blob);
	Sha256::Hash(Blob, sizeof(Blob), Hash);
	strcpy(sOut, "SHA256:");
	ToBase64(Hash, sizeof(Hash), sOut + strlen(sOut));
	sOut[strlen(sOut) - 1] = '\0'; //The = at the end is left out.
}

bool SshSettings::LoadHostKey(void)
{
	DataDocument Data;
	if(!LoadData(&Data, HOST_KEY_FILE))
	{
		return false;
	}
	const char *sKey = Data.GetText("key");
	if(sKey)
	{
		if(FromHex(sKey, this->Key, sizeof(this->Key)))
		{
			return true;
		}
		printf(HOST_KEY_FILE ": that is not a key. Delete the file to get a new one.\n");
		return false;
	}

	byte Public[ED25519_PUBLIC_KEY];
	byte Blob[KEY_BLOB];
	char sHex[ED25519_SECRET_KEY * 2 + 1];
	char sBase64[BASE64_SIZE(KEY_BLOB)];
	char sText[512];
	Ed25519::MakeKeys(Public, this->Key);
	ToHex(this->Key, sizeof(this->Key), sHex);
	snprintf(sText, sizeof(sText), "# The secret key by which clients know this system again. Who has it can pretend to be this system.\r\n"
		"key: %s\r\n", sHex);
	if(!WriteText(HOST_KEY_FILE, sText))
	{
		printf("The new host key could not be written to AppData\\" SSH_NAME ": %s\n"
			"It is only for this time, and clients will warn that it changed.\n", FileSystem::LastErrorText());
		return true;
	}
	MakeBlob(Public, Blob);
	ToBase64(Blob, sizeof(Blob), sBase64);
	snprintf(sText, sizeof(sText), KEY_TYPE " %s TediOS\r\n", sBase64);
	WriteText(PUBLIC_FILE, sText);
	WipeBytes(sHex, sizeof(sHex));
	printf("A new host key was made.\n");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SshSettings::SetPassword(const char *sPassword)
{
	byte Salt[SALT_SIZE];
	byte Hash[PBKDF2_SIZE];
	char sSalt[SALT_SIZE * 2 + 1];
	char sHash[PBKDF2_SIZE * 2 + 1];
	char sText[512];
	GetRandomBytes(Salt, sizeof(Salt));
	Pbkdf2(sPassword, Salt, sizeof(Salt), PASSWORD_ROUNDS, Hash);
	ToHex(Salt, sizeof(Salt), sSalt);
	ToHex(Hash, sizeof(Hash), sHash);
	snprintf(sText, sizeof(sText), "# The password of SSHSERV, as a hash (PBKDF2, SHA-512). To change it: sshserv password\r\n"
		"rounds: %u\r\nsalt: %s\r\nhash: %s\r\n", PASSWORD_ROUNDS, sSalt, sHash);
	return WriteText(PASSWORD_FILE, sText);
}

//Reads the password file. False if there is none, or it is not valid.
static bool ReadPassword(uint *pRounds, byte *pSalt, byte *pHash)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(SSH_NAME, PASSWORD_FILE, sPath);
	DataDocument Data;
	if(!Data.Load(sPath))
	{
		return false;
	}
	const int iRounds = Data.GetInt("rounds");
	*pRounds = iRounds;
	return iRounds > 0 && iRounds <= MAX_ROUNDS && FromHex(Data.GetText("salt"), pSalt, SALT_SIZE)
		&& FromHex(Data.GetText("hash"), pHash, PBKDF2_SIZE);
}

bool SshSettings::HasPassword(void)
{
	uint uRounds;
	byte Salt[SALT_SIZE];
	byte Hash[PBKDF2_SIZE];
	return ReadPassword(&uRounds, Salt, Hash);
}

bool SshSettings::CheckPassword(const char *sPassword)
{
	uint uRounds;
	byte Salt[SALT_SIZE];
	byte Hash[PBKDF2_SIZE];
	byte Given[PBKDF2_SIZE];
	if(!ReadPassword(&uRounds, Salt, Hash))
	{
		return false;
	}
	Pbkdf2(sPassword, Salt, sizeof(Salt), uRounds, Given);
	return SameBytes(Given, Hash, sizeof(Hash));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The text of authorized_keys, NULL if there is none. For free().
static char *ReadKeys(void)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	AppSettings::GetPath(SSH_NAME, KEYS_FILE, sPath);
	if(!FileSystem::GetFileInfo(sPath, &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY) || Info.uSize == 0
		|| Info.uSize > MAX_KEYS_FILE)
	{
		return NULL;
	}
	File Input(sPath, FILE_READ);
	char *pText = (char *)calloc(Info.uSize + 1, 1);
	if(pText && (!Input.IsOpen() || Input.Read(pText, (uint)Info.uSize) != Info.uSize))
	{
		free(pText);
		pText = NULL;
	}
	return pText;
}

//Takes the next key from the text: its KEY_BLOB bytes, and what is after it on its line. False after the last. A line that is
//	empty, starts with #, or has a key of another kind is skipped.
static bool NextKey(const char **pText, byte *pBlob, const char **pName, uint *pNameLength)
{
	const char *sLine = *pText;
	while(*sLine)
	{
		uint uLength = 0;
		while(sLine[uLength] && sLine[uLength] != '\r' && sLine[uLength] != '\n')
		{
			uLength++;
		}
		const char *sNext = sLine + uLength;
		while(*sNext == '\r' || *sNext == '\n')
		{
			sNext++;
		}

		const uint uType = strlen(KEY_TYPE);
		if(uLength > uType && strncmp(sLine, KEY_TYPE, uType) == 0 && sLine[uType] == ' ')
		{
			const uint uStart = uType + 1;
			uint uEnd = uStart;
			while(uEnd < uLength && sLine[uEnd] != ' ')
			{
				uEnd++;
			}
			if(FromBase64(sLine + uStart, uEnd - uStart, pBlob, KEY_BLOB) == KEY_BLOB)
			{
				uEnd += (uEnd < uLength) ? 1 : 0;
				*pName = sLine + uEnd;
				*pNameLength = uLength - uEnd;
				*pText = sNext;
				return true;
			}
		}
		sLine = sNext;
	}
	return false;
}

bool SshSettings::HasKeys(void)
{
	char *pKeys = ReadKeys();
	const char *sText = pKeys;
	const char *sName;
	uint uName;
	byte Blob[KEY_BLOB];
	const bool bAny = pKeys && NextKey(&sText, Blob, &sName, &uName);
	free(pKeys);
	return bAny;
}

bool SshSettings::IsAuthorized(const byte *pPublicKey, char *sName, uint uMaxName)
{
	byte Wanted[KEY_BLOB];
	byte Blob[KEY_BLOB];
	char *pKeys = ReadKeys();
	const char *sText = pKeys;
	const char *sFound;
	uint uFound;
	bool bFound = false;
	MakeBlob(pPublicKey, Wanted);
	while(pKeys && !bFound && NextKey(&sText, Blob, &sFound, &uFound))
	{
		bFound = memcmp(Blob, Wanted, KEY_BLOB) == 0;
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
