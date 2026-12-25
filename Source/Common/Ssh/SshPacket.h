////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SSHPACKET_H_
#define _SSH_SSHPACKET_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The messages of SSH: their numbers, and writing and reading what is in them (RFC 4251, 5). Numbers have their highest byte
        first. A string is a number of bytes and those bytes, without a zero at the end.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The connection itself, RFC 4253:
#define SSH_DISCONNECT			1
#define SSH_IGNORE				2
#define SSH_UNIMPLEMENTED		3
#define SSH_DEBUG				4
#define SSH_SERVICE_REQUEST		5
#define SSH_SERVICE_ACCEPT		6
#define SSH_KEXINIT				20	//Key exchange: the algorithms that a side knows.
#define SSH_NEWKEYS				21	//What follows has the new keys.
#define SSH_KEX_ECDH_INIT		30
#define SSH_KEX_ECDH_REPLY		31

//Logging in, RFC 4252:
#define SSH_USERAUTH_REQUEST	50
#define SSH_USERAUTH_FAILURE	51
#define SSH_USERAUTH_SUCCESS	52
#define SSH_USERAUTH_BANNER		53	//Text for the user.
#define SSH_USERAUTH_PK_OK		60
#define SSH_USERAUTH_QUESTIONS	60	//The same number, after a request for "keyboard-interactive" (RFC 4256).
#define SSH_USERAUTH_ANSWERS	61

//Channels, RFC 4254:
#define SSH_GLOBAL_REQUEST		80
#define SSH_REQUEST_SUCCESS		81
#define SSH_REQUEST_FAILURE		82
#define SSH_CHANNEL_OPEN		90
#define SSH_CHANNEL_CONFIRM		91
#define SSH_CHANNEL_REFUSE		92
#define SSH_CHANNEL_WINDOW		93	//The other side can send more.
#define SSH_CHANNEL_DATA		94
#define SSH_CHANNEL_EXTRA_DATA	95
#define SSH_CHANNEL_EOF			96
#define SSH_CHANNEL_CLOSE		97
#define SSH_CHANNEL_REQUEST		98
#define SSH_CHANNEL_SUCCESS		99
#define SSH_CHANNEL_FAILURE		100

//Why a side disconnects:
#define SSH_REASON_PROTOCOL		2
#define SSH_REASON_KEY_EXCHANGE	3
#define SSH_REASON_SERVICE		7
#define SSH_REASON_BY_APP		11
#define SSH_REASON_TOO_MANY		12
#define SSH_REASON_NO_LOGIN		14

#define SSH_KEY_TYPE			"ssh-ed25519"	//Of the keys of servers and users.
#define SSH_SERVICE_LOGIN		"ssh-userauth"
#define SSH_SERVICE_CHANNELS	"ssh-connection"
#define SSH_DATA_ERRORS			1		//The kind of extra data.
#define SSH_MAX_DATA			32768	//Of one message for a channel.
#define SSH_MAX_PAYLOAD			(SSH_MAX_DATA + 1024)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A message that is being made, in memory of the caller. What does not fit sets bFull, and the message is not sent.
class SshWriter {
public:
	SshWriter(byte *pMemory, uint uSize);

	void Start(byte uMessage);	//A new message.
	void Byte(byte uValue);
	void Number(uint uValue);
	void Long(ui64 uValue);
	void Bytes(const void *pIn, uint uBytes);
	void String(const void *pIn, uint uBytes);
	void Text(const char *sText);
	void BigNumber(const byte *pIn, uint uBytes);	//Not negative, its highest byte first.

	byte *pData;
	uint uUsed;
	bool bFull;

private:
	uint uSize;
};

//A SshWriter with its own memory, for the short messages.
class SshMessage : public SshWriter {
public:
	SshMessage(byte uMessage) : SshWriter(Memory, sizeof(Memory)) { this->Start(uMessage); }

private:
	byte Memory[1024];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A message that was received. Reading past its end gives zeros and sets bBad: that only has to be checked at the end.
class SshReader {
public:
	SshReader(void) { this->Set(NULL, 0); }

	void Set(const byte *pIn, uint uBytes);
	byte Byte(void);
	uint Number(void);
	ui64 Long(void);
	const byte *Bytes(uint uBytes);				//NULL if there are not so many.
	const byte *String(uint *pBytes);			//Never NULL, but 0 bytes if it is bad.
	bool Text(char *sOut, uint uMaxSize);		//A string as text. False if it is cut off, or there is a zero in it.
	char *TakeText(void);						//The same of any length, for free(). NULL if it is bad, has a zero in it, or without memory.
	bool Is(const char *sText);					//Reads a string, and compares it.

	const byte *pData;
	uint uLeft;
	bool bBad;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
