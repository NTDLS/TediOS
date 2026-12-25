////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SSHKEYS_H_
#define _SSH_SSHKEYS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The keys of servers and users: Ed25519, in the forms that the files and SSH have them.

    In a file of OpenSSH a public key is one line: "ssh-ed25519 AAAA... name". What is after ssh-ed25519 is its blob as Base64: the type and the key,
        as SSH sends them. A secret key is in a YAML file, as hexadecimal text after "key:".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"
#include "../TweetNaCl/NaCl.h"
#include "SshPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SSH_KEY_BLOB			(4 + sizeof(SSH_KEY_TYPE) - 1 + 4 + ED25519_PUBLIC_KEY)
#define SSH_FINGERPRINT_SIZE	64
#define SSH_KEY_LINE			128		//Room for the type and the blob as text.

namespace SshKeys {
	void MakeBlob(const byte *pPublicKey, byte *pOut);				//SSH_KEY_BLOB bytes.
	void MakeLine(const byte *pPublicKey, char *sOut);				//"ssh-ed25519 AAAA...". Room for SSH_KEY_LINE.
	void GetFingerprint(const byte *pPublicKey, char *sOut);		//As OpenSSH displays it: "SHA256:" and the hash of the blob. Room for SSH_FINGERPRINT_SIZE.
	const byte *PublicOf(const byte *pSecretKey);					//A secret key has it at its end.

	//Finds the key in a line that is not longer than uLength: gives its public key, and where the text after it starts. False if there is none.
	bool ReadLine(const char *sLine, uint uLength, byte *pPublicKey, uint *pAfter);

	//The files are in the directory AppData of an application.
	char *ReadText(const char *sApplicationName, const char *sFile);	//All of it, for free(). NULL if there is none, or it is empty or too large.
	bool WriteText(const char *sApplicationName, const char *sFile, const char *sText);	//Also makes the directory.

	//Reads the secret key of sFile, ED25519_SECRET_KEY bytes. If there is none, it makes one, and writes the public half to sPublicFile with sName after
	//	it. sComment is the first line of sFile. False after displaying what is wrong.
	bool LoadOrMake(const char *sApplicationName, const char *sFile, const char *sPublicFile, const char *sComment, const char *sName, byte *pOut,
		bool *pMade);
	bool Load(const char *sApplicationName, const char *sFile, byte *pOut);	//Only reads it. False if there is none, or after displaying what is wrong.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
