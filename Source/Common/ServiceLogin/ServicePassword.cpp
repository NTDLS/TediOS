////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SERVICELOGIN_SERVICEPASSWORD_CPP_
#define _SERVICELOGIN_SERVICEPASSWORD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ServicePassword.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "../TweetNaCl/NaCl.h"
#include "../TweetNaCl/Pbkdf2.h"
#include "ServicePassword.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PASSWORD_FILE		"Password.yaml"
#define PASSWORD_ROUNDS		200000
#define MAX_ROUNDS			10000000
#define SALT_SIZE			16

#define KEY_INTERVAL		20		//Milliseconds
#define GUESS_DELAY			500		//Milliseconds for each wrong password before.
#define GUESS_MAX_DELAY		10000
#define GUESS_FORGET		(10 * 60 * 1000)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ServicePassword::ServicePassword(const char *sApplicationName)
{
	this->sApplicationName = sApplicationName;
	memset(&this->GuessLock, 0, sizeof(this->GuessLock));
	memset(&this->HashLock, 0, sizeof(this->HashLock));
	memset(this->Guesses, 0, sizeof(this->Guesses));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ToHex(const byte *pIn, uint uBytes, char *sOut)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		snprintf(sOut + uByte * 2, 3, "%02x", pIn[uByte]);
	}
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

bool ServicePassword::Set(const char *sPassword) const
{
	byte Salt[SALT_SIZE];
	byte Hash[PBKDF2_SIZE];
	char sSalt[SALT_SIZE * 2 + 1];
	char sHash[PBKDF2_SIZE * 2 + 1];
	char sText[512];
	char sPath[APPLICATION_MAX_PATH];
	GetRandomBytes(Salt, sizeof(Salt));
	Pbkdf2(sPassword, Salt, sizeof(Salt), PASSWORD_ROUNDS, Hash);
	ToHex(Salt, sizeof(Salt), sSalt);
	ToHex(Hash, sizeof(Hash), sHash);
	snprintf(sText, sizeof(sText), "# The password of %s, as a hash (PBKDF2, SHA-512). To change it: %s password\r\n"
		"rounds: %u\r\nsalt: %s\r\nhash: %s\r\n", this->sApplicationName, this->sApplicationName, PASSWORD_ROUNDS, sSalt, sHash);

	AppSettings::GetPath(this->sApplicationName, "", sPath);
	const uint uDirectory = strlen(sPath);
	if(uDirectory && sPath[uDirectory - 1] == '\\')
	{
		sPath[uDirectory - 1] = '\0';
	}
	FileSystem::CreateDirectory(sPath); //It can exist already.
	AppSettings::GetPath(this->sApplicationName, PASSWORD_FILE, sPath);
	File Output;
	const uint uLength = strlen(sText);
	return Output.Open(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) && Output.Write(sText, uLength) == uLength;
}

//False if there is no file, or it is not valid.
bool ServicePassword::Read(uint *pRounds, byte *pSalt, byte *pHash) const
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(this->sApplicationName, PASSWORD_FILE, sPath);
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

bool ServicePassword::IsSet(void) const
{
	uint uRounds;
	byte Salt[SALT_SIZE];
	byte Hash[PBKDF2_SIZE];
	return this->Read(&uRounds, Salt, Hash);
}

bool ServicePassword::Matches(const char *sPassword) const
{
	uint uRounds;
	byte Salt[SALT_SIZE];
	byte Hash[PBKDF2_SIZE];
	byte Given[PBKDF2_SIZE];
	if(!this->Read(&uRounds, Salt, Hash))
	{
		return false;
	}
	Pbkdf2(sPassword, Salt, sizeof(Salt), uRounds, Given);
	return SameBytes(Given, Hash, sizeof(Hash));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The wrong passwords of this address. Without bAdd, NULL if there were none. Needs GuessLock.
ServicePassword::GUESSES *ServicePassword::FindGuesses(uint uIp, bool bAdd)
{
	const uint uNow = GetTickCount();
	GUESSES *pOldest = &this->Guesses[0];
	for(uint uAt = 0; uAt < GUESS_ADDRESSES; uAt++)
	{
		GUESSES *pGuesses = &this->Guesses[uAt];
		if(pGuesses->uCount && uNow - pGuesses->uLast > GUESS_FORGET)
		{
			pGuesses->uCount = 0;
		}
		if(pGuesses->uCount && pGuesses->uIp == uIp)
		{
			return pGuesses;
		}
		if(!pGuesses->uCount || (pOldest->uCount && uNow - pGuesses->uLast > uNow - pOldest->uLast))
		{
			pOldest = pGuesses;
		}
	}
	if(!bAdd)
	{
		return NULL;
	}
	pOldest->uIp = uIp;
	pOldest->uCount = 0;
	return pOldest;
}

bool ServicePassword::Check(uint uIp, const char *sPassword)
{
	uint uDelay = 0;
	{
		MutexGuard Guard(&this->GuessLock);
		const GUESSES *pGuesses = this->FindGuesses(uIp, false);
		uDelay = pGuesses ? pGuesses->uCount * GUESS_DELAY : 0;
	}
	Sleep((uDelay < GUESS_MAX_DELAY) ? uDelay : GUESS_MAX_DELAY);
	bool bGood;
	{
		MutexGuard Guard(&this->HashLock);
		bGood = this->Matches(sPassword);
	}
	MutexGuard Guard(&this->GuessLock);
	GUESSES *pGuesses = this->FindGuesses(uIp, !bGood);
	if(pGuesses)
	{
		pGuesses->uCount = bGood ? 0 : pGuesses->uCount + 1;
		pGuesses->uLast = GetTickCount();
	}
	return bGood;
}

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

int ServicePassword::Change(const char *sPassword) const
{
	char sFirst[SERVICE_MAX_PASSWORD + 1];
	char sSecond[SERVICE_MAX_PASSWORD + 1];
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
	if(strlen(sPassword) < SERVICE_MIN_PASSWORD || strlen(sPassword) > SERVICE_MAX_PASSWORD)
	{
		printf("A password has %u to %u characters. It was not changed.\n", SERVICE_MIN_PASSWORD, SERVICE_MAX_PASSWORD);
		return 1;
	}
	if(!this->Set(sPassword))
	{
		printf("It could not be written to AppData\\%s: %s\n", this->sApplicationName, FileSystem::LastErrorText());
		return 1;
	}
	printf("The password was changed.\n");
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
