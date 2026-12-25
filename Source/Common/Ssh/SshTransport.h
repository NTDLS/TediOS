////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SSHTRANSPORT_H_
#define _SSH_SSHTRANSPORT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The encrypted connection under SSH (RFC 4253). It knows one good algorithm for each thing, which every client
        and server of the last ten years has too:

        Key exchange: curve25519-sha256 (RFC 8731), in the strict way of OpenSSH, so that nobody can remove messages.
        Host key: ssh-ed25519 (RFC 8709)
        Encryption: chacha20-poly1305@openssh.com. It also seals the messages.

    The other side can ask for new keys at any time, and OpenSSH does after an hour or a gigabyte. This one never asks for them. What other threads
        send waits meanwhile.

    A server calls OpenServer() for a client that connected. A client connects Connection, calls OpenClient(), and then has to look at ServerKey():
        everybody can have a key, so only that one tells whether it is the right server.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"
#include "../Crypto/Sha256.h"
#include "../TweetNaCl/NaCl.h"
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

	//After the connection was made: until all is encrypted.
	bool OpenServer(const byte *pHostKey);	//ED25519_SECRET_KEY bytes.
	bool OpenClient(void);
	uint Receive(SshReader *pOut, uint uTimeout);	//SSH_*. What pOut points to is valid until the next call. One thread only.
	bool Send(const SshWriter *pMessage);	//Any thread.
	void Disconnect(uint uReason, const char *sText);	//Tells the other side why, if it still can.

	void Close(void);						//Any thread. Ends what waits in the others.

	const char *Error(void) const { return this->sError; }				//"" if nothing was wrong.
	const char *PeerReason(void) const { return this->sPeerReason; }	//Why the other side disconnected, or "" if it did not say it.
	static void MakePrintable(char *sText);	//For text of the other side: what is not a character that can be printed becomes a question mark.
	const char *PeerVersion(void) const { return this->sPeerVersion; }
	const byte *ServerKey(void) const { return this->ServerPublicKey; }	//For a client: ED25519_PUBLIC_KEY bytes. The server has proved that it is its own.
	const byte *SessionId(void) const { return this->SessionHash; }	//SHA256_SIZE bytes, the hash of the first key exchange.

	TcpConnection Connection;

private:
	bool ReadVersion(void);
	uint ReadPacket(SshReader *pOut, uint uTimeout);		//Any message, also those of this class.
	bool SendPacket(const SshWriter *pMessage);				//Without waiting for a key exchange. Needs SendLock.
	bool SendDirect(const SshWriter *pMessage);				//The same, takes the lock.
	bool SendKeyInit(void);
	bool Start(void);
	bool ExchangeKeys(SshReader *pPeerInit);				//After the other side sent its SSH_KEXINIT.
	bool CheckAlgorithms(SshReader *pPeerInit, bool *pSkip);	//pSkip: it has guessed wrong, so its next message does not count.
	bool AnswerClient(Sha256 *pExchange, const byte *pPublic, const byte *pSecret, SshWriter *pShared, byte *pHash);
	bool AskServer(Sha256 *pExchange, const byte *pPublic, const byte *pSecret, SshWriter *pShared, byte *pHash);
	bool ReadKeyMessage(byte uMessage, SshReader *pOut);
	void MakeKeys(byte cLetter, const byte *pSecretNumber, uint uSecretBytes, const byte *pHash, byte *pOut);
	void TakeReason(SshReader *pMessage);					//Of a SSH_DISCONNECT.
	bool Fail(const char *sWhy);							//Always false.

	bool bServer;				//This side.
	const byte *pHostKey;		//Of a server.
	byte ServerPublicKey[ED25519_PUBLIC_KEY];
	char sPeerVersion[SSH_VERSION_SIZE];
	char sPeerReason[256];
	const char *sError;

	bool bFirstDone;			//The first key exchange.
	bool bStrict;				//The other side knows strict key exchange.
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
