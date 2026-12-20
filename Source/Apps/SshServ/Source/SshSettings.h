////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHSETTINGS_H_
#define _SSHSERV_SSHSETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What SSHSERV keeps in AppData\SshServ:

        Settings.yaml       The settings. They are read once, at the start. What is not in it has its default.
        HostKey.yaml        The secret key by which a client knows this system again. Made at the first start.
        HostKey.pub         Its public half, as OpenSSH writes it, to compare with what a client displays.
        Password.yaml       The password as a hash, see SetPassword(). Nobody can log in with a password without it.
        authorized_keys     The keys that can log in, one per line, as in the files of OpenSSH: "ssh-ed25519 AAAA... name".

    The last two are read for every login, so they can change while it runs.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/TweetNaCl/NaCl.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SSH_NAME				"SshServ"	//The directory in AppData.
#define SSH_DEFAULT_PORT		22
#define SSH_DEFAULT_CLIENTS		8
#define SSH_MAX_CLIENTS			64
#define SSH_DEFAULT_LOGIN		60			//Seconds
#define SSH_MIN_PASSWORD		8
#define SSH_MAX_PASSWORD		128
#define SSH_FINGERPRINT_SIZE	64

class SshSettings {
public:
	SshSettings(void);
	~SshSettings(void);

	bool Load(void);				//False after displaying what is wrong.
	bool LoadHostKey(void);			//Or makes it. False after displaying what is wrong.

	static bool SetPassword(const char *sPassword);	//False if the file can not be written.
	static bool HasPassword(void);
	static bool HasKeys(void);
	static bool CheckPassword(const char *sPassword);	//Takes a good part of a second, on purpose.
	static bool IsAuthorized(const byte *pPublicKey, char *sName, uint uMaxName);	//sName gets what is after the key in the file.

	//As OpenSSH displays it: "SHA256:" and the hash of the key.
	static void GetFingerprint(const byte *pPublicKey, char *sOut);	//Room for SSH_FINGERPRINT_SIZE.

	const byte *HostKey(void) const { return this->Key; }			//ED25519_SECRET_KEY bytes.
	const byte *PublicKey(void) const { return this->Key + ED25519_SECRET_KEY - ED25519_PUBLIC_KEY; }

	uint uPort;
	uint uMaxClients;		//Connections at the same time.
	uint uLoginTime;		//Milliseconds that a client has to log in.
	bool bPasswordLogin;
	bool bKeyLogin;
	bool bLog;				//Print who connects.
	bool bLogFile;			//Write that to Log.txt too.

private:
	byte Key[ED25519_SECRET_KEY];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
