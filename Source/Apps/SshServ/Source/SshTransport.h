////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHTRANSPORT_H_
#define _SSHSERV_SSHTRANSPORT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The encrypted connection under SSH (RFC 4253). It knows one good algorithm for each thing, which every client of the last ten
        years has too:

        Key exchange: curve25519-sha256 (RFC 8731), in the strict way of OpenSSH, so that nobody can remove messages.
        Host key: ssh-ed25519 (RFC 8709)
        Encryption: chacha20-poly1305@openssh.com. It also seals the messages.

    The client can ask for new keys at any time, and does after an hour or a gigabyte. What other threads send waits meanwhile.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/Crypto/Sha256.h"
#include "../../../Common/TweetNaCl/NaCl.h"
#include "SshPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SSH_VERSION_SIZE	256
#define SSH_PACKET_SIZE		(SSH_MAX_PAYLOAD + 512)	//With its padding and its seal.
#define SSH_KEYS_SIZE		64						//For one direction: that of the contents, and that of the length.
#define SSH_KEXINIT_SIZE	512						//Of ours.

#define SSH_RECEIVED		0
#define SSH_TIMEOUT			1
#define SSH_CLOSED			2		//Or it was not valid, then Error() says why.

class SshTransport {
public:
	SshTransport(void);
	~SshTransport(void);

	bool Open(const byte *pHostKey);		//ED25519_SECRET_KEY bytes. After the client connected: until all is encrypted.
	uint Receive(SshReader *pOut, uint uTimeout);	//SSH_*. What pOut points to is valid until the next call. One thread only.
	bool Send(const SshWriter *pMessage);	//Any thread.
	void Disconnect(uint uReason, const char *sText);	//Tells the client why, if it still can.

	void Close(void);						//Any thread. Ends what waits in the others.

	const char *Error(void) const { return this->sError; }
	const char *ClientVersion(void) const { return this->sClientVersion; }
	const byte *SessionId(void) const { return this->SessionHash; }	//SHA256_SIZE bytes, the hash of the first key exchange.

	TcpConnection Connection;

private:
	bool ReadVersion(void);
	uint ReadPacket(SshReader *pOut, uint uTimeout);		//Any message, also those of this class.
	bool SendPacket(const SshWriter *pMessage);				//Without waiting for a key exchange. Needs SendLock.
	bool SendDirect(const SshWriter *pMessage);				//The same, takes the lock.
	bool SendKeyInit(void);
	bool ExchangeKeys(SshReader *pClientInit);				//After the client sent its SSH_KEXINIT.
	bool ReadKeyMessage(byte uMessage, SshReader *pOut);
	void MakeKeys(byte cLetter, const byte *pSecretNumber, uint uSecretBytes, const byte *pHash, byte *pOut);
	bool Fail(const char *sWhy);							//Always false.

	const byte *pHostKey;
	char sClientVersion[SSH_VERSION_SIZE];
	const char *sError;

	bool bFirstDone;			//The first key exchange.
	bool bStrict;				//The client knows strict key exchange.
	byte SessionHash[SHA256_SIZE];
	byte OurInit[SSH_KEXINIT_SIZE];
	uint uOurInit;				//0 while it was not sent for this key exchange.

	//Receiving:
	byte In[SSH_PACKET_SIZE];
	uint uInUsed;
	uint uInDone;				//Of those, the bytes of the last message.
	bool bReceiveKeys;
	byte ReceiveKeys[SSH_KEYS_SIZE];
	uint uReceiveNumber;		//Of the next message.

	//Sending:
	Mutex SendLock;
	Event SendAllowed;			//Not set during a key exchange.
	volatile bool bExchanging;
	byte Out[SSH_PACKET_SIZE];
	bool bSendKeys;
	byte SendKeys[SSH_KEYS_SIZE];
	uint uSendNumber;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
