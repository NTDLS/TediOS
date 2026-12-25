////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SSHKEYS_CPP_
#define _SSH_SSHKEYS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SshKeys.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Base64.h"
#include "../Crypto/Sha256.h"
#include "../Text/Text.h"
#include "SshKeys.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_TEXT		(1024 * 1024)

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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SshKeys::MakeBlob(const byte *pPublicKey, byte *pOut)
{
	SshWriter Blob(pOut, SSH_KEY_BLOB);
	Blob.Text(SSH_KEY_TYPE);
	Blob.String(pPublicKey, ED25519_PUBLIC_KEY);
}

void SshKeys::MakeLine(const byte *pPublicKey, char *sOut)
{
	byte Blob[SSH_KEY_BLOB];
	MakeBlob(pPublicKey, Blob);
	strcpy(sOut, SSH_KEY_TYPE " ");
	ToBase64(Blob, sizeof(Blob), sOut + strlen(sOut));
}

void SshKeys::GetFingerprint(const byte *pPublicKey, char *sOut)
{
	byte Blob[SSH_KEY_BLOB];
	byte Hash[SHA256_SIZE];
	MakeBlob(pPublicKey, Blob);
	Sha256::Hash(Blob, sizeof(Blob), Hash);
	strcpy(sOut, "SHA256:");
	ToBase64(Hash, sizeof(Hash), sOut + strlen(sOut));
	sOut[strlen(sOut) - 1] = '\0'; //The = at the end is left out.
}

const byte *SshKeys::PublicOf(const byte *pSecretKey)
{
	return pSecretKey + ED25519_SECRET_KEY - ED25519_PUBLIC_KEY;
}

bool SshKeys::ReadLine(const char *sLine, uint uLength, byte *pPublicKey, uint *pAfter)
{
	const uint uType = strlen(SSH_KEY_TYPE);
	if(uLength <= uType || strncmp(sLine, SSH_KEY_TYPE, uType) != 0 || sLine[uType] != ' ')
	{
		return false;
	}
	const uint uStart = uType + 1;
	uint uEnd = uStart;
	while(uEnd < uLength && sLine[uEnd] != ' ')
	{
		uEnd++;
	}
	byte Blob[SSH_KEY_BLOB];
	byte Again[SSH_KEY_BLOB];
	if(FromBase64(sLine + uStart, uEnd - uStart, Blob, sizeof(Blob)) != (int)sizeof(Blob))
	{
		return false;
	}
	memcpy(pPublicKey, Blob + sizeof(Blob) - ED25519_PUBLIC_KEY, ED25519_PUBLIC_KEY);
	MakeBlob(pPublicKey, Again);
	*pAfter = uEnd + ((uEnd < uLength) ? 1 : 0);
	return memcmp(Blob, Again, sizeof(Blob)) == 0; //So the type in there is the same.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char *SshKeys::ReadText(const char *sApplicationName, const char *sFile)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	AppSettings::GetPath(sApplicationName, sFile, sPath);
	if(!FileSystem::GetFileInfo(sPath, &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY) || Info.uSize == 0 || Info.uSize > MAX_TEXT)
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

bool SshKeys::WriteText(const char *sApplicationName, const char *sFile, const char *sText)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(sApplicationName, "", sPath);
	const uint uDirectory = strlen(sPath);
	if(uDirectory && sPath[uDirectory - 1] == '\\')
	{
		sPath[uDirectory - 1] = '\0';
	}
	FileSystem::CreateDirectory(sPath); //It can exist already.
	AppSettings::GetPath(sApplicationName, sFile, sPath);
	File Output;
	const uint uLength = strlen(sText);
	return Output.Open(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) && Output.Write(sText, uLength) == uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SshKeys::Load(const char *sApplicationName, const char *sFile, byte *pOut)
{
	DataDocument Data;
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(sApplicationName, sFile, sPath);
	if(!Data.Load(sPath))
	{
		if(Data.Error() != DATA_ERROR_FILE)
		{
			printf("%s, line %u: %s\n", sPath, Data.ErrorLine(), Data.ErrorText());
		}
		return false;
	}
	if(!FromHex(Data.GetText("key"), pOut, ED25519_SECRET_KEY))
	{
		printf("%s: that is not a key. Delete the file to get a new one.\n", sPath);
		return false;
	}
	return true;
}

bool SshKeys::LoadOrMake(const char *sApplicationName, const char *sFile, const char *sPublicFile, const char *sComment, const char *sName, byte *pOut,
	bool *pMade)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	AppSettings::GetPath(sApplicationName, sFile, sPath);
	*pMade = false;
	if(FileSystem::GetFileInfo(sPath, &Info))
	{
		return Load(sApplicationName, sFile, pOut); //Never replaces one, also when it can not be read.
	}

	byte Public[ED25519_PUBLIC_KEY];
	char sHex[ED25519_SECRET_KEY * 2 + 1];
	char sLine[SSH_KEY_LINE];
	char sText[512];
	Ed25519::MakeKeys(Public, pOut);
	ToHex(pOut, ED25519_SECRET_KEY, sHex);
	snprintf(sText, sizeof(sText), "# %s\r\nkey: %s\r\n", sComment, sHex);
	*pMade = WriteText(sApplicationName, sFile, sText);
	WipeBytes(sHex, sizeof(sHex));
	WipeBytes(sText, sizeof(sText));
	if(!*pMade)
	{
		printf("The new key could not be written to %s: %s\n", sPath, FileSystem::LastErrorText());
		return true;
	}
	MakeLine(Public, sLine);
	snprintf(sText, sizeof(sText), "%s %s\r\n", sLine, sName);
	WriteText(sApplicationName, sPublicFile, sText);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
