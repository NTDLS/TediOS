////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SERVICELOGIN_SERVICEPASSWORD_H_
#define _SERVICELOGIN_SERVICEPASSWORD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The password that clients of a server need, like SshServ and RdpServ. Only a hash of it is kept, in AppData\<application>\Password.yaml.
        Nobody can log in without that file.

            ServicePassword Password("MyServ");
            if(!Password.Check(uIp, sGiven))
            {
                //Wrong. The next one from this address has to wait longer.
            }

    The file is read for every login, so the password can change while the server runs.

    An application that uses it names the directory in its Build.bat: BuildApplication.bat "%~dp0" NAME ServiceLogin
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SERVICE_MIN_PASSWORD	8
#define SERVICE_MAX_PASSWORD	128
#define GUESS_ADDRESSES			64		//That gave a wrong password last. A new one takes the place of the oldest.

class ServicePassword {
public:
	ServicePassword(const char *sApplicationName);	//The directory in AppData, a text that stays.

	bool IsSet(void) const;
	bool Set(const char *sPassword) const;			//False if the file can not be written.
	//Takes a good part of a second, on purpose, and longer after each wrong one from the same address. Any thread can call it.
	bool Check(uint uIp, const char *sPassword);

	//For "<application> password [text]" on the command line: asks for a new password if sPassword is empty, stores it, and
	//	displays how that went. Returns the exit code.
	int Change(const char *sPassword) const;

private:
	struct GUESSES {
		uint uIp;
		uint uCount;
		uint uLast;		//When, see GetTickCount().
	};

	bool Read(uint *pRounds, byte *pSalt, byte *pHash) const;
	bool Matches(const char *sPassword) const;
	GUESSES *FindGuesses(uint uIp, bool bAdd);

	const char *sApplicationName;
	Mutex GuessLock;
	GUESSES Guesses[GUESS_ADDRESSES];
	Mutex HashLock;		//One password at a time: else many clients together could keep all CPUs busy.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
