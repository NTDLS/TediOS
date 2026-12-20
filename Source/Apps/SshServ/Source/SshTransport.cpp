////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHTRANSPORT_CPP_
#define _SSHSERV_SSHTRANSPORT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SshTransport.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/String.H"
#include "../../../Common/Crypto/ChaCha20.h"
#include "SshTransport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SERVER_VERSION		"SSH-2.0-TediOS_1.0"

#define KEX_NAME			"curve25519-sha256"
#define KEX_OLD_NAME		"curve25519-sha256@libssh.org"		//The same, before it was in a standard.
#define STRICT_SERVER		"kex-strict-s-v00@openssh.com"
#define STRICT_CLIENT		"kex-strict-c-v00@openssh.com"
#define HOST_KEY_NAME		"ssh-ed25519"
#define CIPHER_NAME			"chacha20-poly1305@openssh.com"
#define MAC_NAME			"hmac-sha2-256"						//Not used with this cipher, but the list can not be empty.

#define LENGTH_SIZE			4
#define COOKIE_SIZE			16
#define MIN_PADDING			4
#define BLOCK_SIZE			8
#define SETUP_TIMEOUT		20000	//Milliseconds that the client can be silent during a key exchange.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SshTransport::SshTransport(void)
{
	memset(&this->SendLock, 0, sizeof(this->SendLock));
	memset(&this->SendAllowed, 0, sizeof(this->SendAllowed));
	this->pHostKey = NULL;
	this->sClientVersion[0] = '\0';
	this->sError = "";
	this->bFirstDone = false;
	this->bStrict = false;
	this->uOurInit = 0;
	this->uInUsed = 0;
	this->uInDone = 0;
	this->bReceiveKeys = false;
	this->uReceiveNumber = 0;
	this->bExchanging = true;
	this->bSendKeys = false;
	this->uSendNumber = 0;
}

SshTransport::~SshTransport(void)
{
	WipeBytes(this->ReceiveKeys, sizeof(this->ReceiveKeys));
	WipeBytes(this->SendKeys, sizeof(this->SendKeys));
}

bool SshTransport::Fail(const char *sWhy)
{
	this->sError = sWhy;
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SshTransport::Open(const byte *pHostKey)
{
	this->pHostKey = pHostKey;
	if(!this->Connection.SendText(SERVER_VERSION "\r\n") || !this->ReadVersion() || !this->SendKeyInit())
	{
		return false;
	}
	SshReader Init;
	return this->ReadKeyMessage(SSH_KEXINIT, &Init) && this->ExchangeKeys(&Init);
}

bool SshTransport::ReadVersion(void)
{
	if(!this->Connection.ReceiveLine(this->sClientVersion, sizeof(this->sClientVersion), SETUP_TIMEOUT))
	{
		this->sClientVersion[0] = '\0';
		return this->Fail("it did not say its version");
	}
	if(strncmp(this->sClientVersion, "SSH-2.0-", 8) != 0 && strncmp(this->sClientVersion, "SSH-1.99-", 9) != 0)
	{
		return this->Fail("it is not a client of SSH 2");
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The nonce of a message is its number.
static void MakeNonce(uint uNumber, byte *pOut)
{
	memset(pOut, 0, CHACHA20_NONCE);
	pOut[4] = (byte)(uNumber >> 24);
	pOut[5] = (byte)(uNumber >> 16);
	pOut[6] = (byte)(uNumber >> 8);
	pOut[7] = (byte)uNumber;
}

static uint ReadNumber(const byte *pIn)
{
	return ((uint)pIn[0] << 24) | (pIn[1] << 16) | (pIn[2] << 8) | pIn[3];
}

//The first block of the stream is the key of the seal, over the encrypted length and contents.
static void MakeSeal(const byte *pKeys, const byte *pNonce, const byte *pPacket, uint uBytes, byte *pOut)
{
	byte Key[POLY1305_KEY];
	ChaCha20(pKeys, pNonce, 0, NULL, Key, sizeof(Key));
	Poly1305(Key, pPacket, uBytes, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A message is its length, the size of the padding, the contents, the padding, and when encrypted its seal. With the keys there
//	is also one for the length only, because that is needed before the rest has arrived.
uint SshTransport::ReadPacket(SshReader *pOut, uint uTimeout)
{
	this->uInUsed -= this->uInDone;
	memmove(this->In, this->In + this->uInDone, this->uInUsed);
	this->uInDone = 0;

	byte Nonce[CHACHA20_NONCE];
	MakeNonce(this->uReceiveNumber, Nonce);
	const uint uSeal = this->bReceiveKeys ? POLY1305_SIZE : 0;
	uint uNeeded = LENGTH_SIZE;
	uint uLength = 0;
	while(this->uInUsed < uNeeded || !uLength)
	{
		if(this->uInUsed >= LENGTH_SIZE && !uLength)
		{
			byte Length[LENGTH_SIZE];
			memcpy(Length, this->In, LENGTH_SIZE);
			if(this->bReceiveKeys)
			{
				ChaCha20(this->ReceiveKeys + CHACHA20_KEY, Nonce, 0, Length, Length, LENGTH_SIZE);
			}
			uLength = ReadNumber(Length);
			const uint uAligned = this->bReceiveKeys ? uLength : uLength + LENGTH_SIZE;
			if(uLength < 1 + 1 + MIN_PADDING || uLength > sizeof(this->In) - LENGTH_SIZE - uSeal || uAligned % BLOCK_SIZE)
			{
				this->Fail("a message had a length that can not be");
				return SSH_CLOSED;
			}
			uNeeded = LENGTH_SIZE + uLength + uSeal;
			continue;
		}
		const uint uGot = this->Connection.Receive(this->In + this->uInUsed, sizeof(this->In) - this->uInUsed, uTimeout);
		if(uGot == NET_TIMEOUT)
		{
			return SSH_TIMEOUT; //What arrived stays for the next time.
		}
		if(uGot == 0 || uGot == NET_ERROR)
		{
			return SSH_CLOSED;
		}
		this->uInUsed += uGot;
	}

	byte *pContents = this->In + LENGTH_SIZE;
	if(this->bReceiveKeys)
	{
		byte Seal[POLY1305_SIZE];
		MakeSeal(this->ReceiveKeys, Nonce, this->In, LENGTH_SIZE + uLength, Seal);
		if(!SameBytes(Seal, pContents + uLength, sizeof(Seal)))
		{
			this->Fail("a message was changed on its way");
			return SSH_CLOSED;
		}
		ChaCha20(this->ReceiveKeys, Nonce, 1, pContents, pContents, uLength);
	}
	const uint uPadding = pContents[0];
	if(uPadding < MIN_PADDING || uPadding + 2 > uLength)
	{
		this->Fail("a message had a padding that can not be");
		return SSH_CLOSED;
	}
	if(++this->uReceiveNumber == 0)
	{
		this->Fail("it sent too many messages with the same keys");
		return SSH_CLOSED;
	}
	pOut->Set(pContents + 1, uLength - 1 - uPadding);
	this->uInDone = uNeeded;
	return SSH_RECEIVED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SshTransport::SendPacket(const SshWriter *pMessage)
{
	const uint uPayload = pMessage->uUsed;
	if(pMessage->bFull || LENGTH_SIZE + 1 + uPayload + BLOCK_SIZE + MIN_PADDING + POLY1305_SIZE > sizeof(this->Out))
	{
		return false;
	}
	const uint uAligned = (this->bSendKeys ? 0 : LENGTH_SIZE) + 1 + uPayload;
	uint uPadding = BLOCK_SIZE - uAligned % BLOCK_SIZE;
	uPadding += (uPadding < MIN_PADDING) ? BLOCK_SIZE : 0;
	const uint uLength = 1 + uPayload + uPadding;

	byte *pContents = this->Out + LENGTH_SIZE;
	this->Out[0] = (byte)(uLength >> 24);
	this->Out[1] = (byte)(uLength >> 16);
	this->Out[2] = (byte)(uLength >> 8);
	this->Out[3] = (byte)uLength;
	pContents[0] = (byte)uPadding;
	memcpy(pContents + 1, pMessage->pData, uPayload);
	GetRandomBytes(pContents + 1 + uPayload, uPadding);
	uint uBytes = LENGTH_SIZE + uLength;
	if(this->bSendKeys)
	{
		byte Nonce[CHACHA20_NONCE];
		MakeNonce(this->uSendNumber, Nonce);
		ChaCha20(this->SendKeys + CHACHA20_KEY, Nonce, 0, this->Out, this->Out, LENGTH_SIZE);
		ChaCha20(this->SendKeys, Nonce, 1, pContents, pContents, uLength);
		MakeSeal(this->SendKeys, Nonce, this->Out, uBytes, this->Out + uBytes);
		uBytes += POLY1305_SIZE;
	}
	if(++this->uSendNumber == 0)
	{
		return this->Fail("too many messages were sent with the same keys");
	}
	return this->Connection.Send(this->Out, uBytes) == uBytes;
}

bool SshTransport::SendDirect(const SshWriter *pMessage)
{
	MutexGuard Guard(&this->SendLock);
	return this->SendPacket(pMessage);
}

bool SshTransport::Send(const SshWriter *pMessage)
{
	for(;;)
	{
		{
			MutexGuard Guard(&this->SendLock);
			if(!this->bExchanging)
			{
				return this->SendPacket(pMessage);
			}
		}
		if(!this->Connection.IsOpen() || (!this->SendAllowed.Wait(SETUP_TIMEOUT) && !this->SendAllowed.IsSet()))
		{
			return false;
		}
	}
}

void SshTransport::Close(void)
{
	this->Connection.Close();
	this->SendAllowed.Set();
}

void SshTransport::Disconnect(uint uReason, const char *sText)
{
	SshMessage Message(SSH_DISCONNECT);
	Message.Number(uReason);
	Message.Text(sText);
	Message.Text("");
	(void)this->SendDirect(&Message);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Takes care of the messages that are not for the caller.
uint SshTransport::Receive(SshReader *pOut, uint uTimeout)
{
	for(;;)
	{
		const uint uResult = this->ReadPacket(pOut, uTimeout);
		if(uResult != SSH_RECEIVED)
		{
			return uResult;
		}
		switch(pOut->pData[0])
		{
			case SSH_IGNORE:
			case SSH_DEBUG:
			case SSH_UNIMPLEMENTED:
				break;
			case SSH_DISCONNECT:
				return SSH_CLOSED;
			case SSH_KEXINIT:
				if(!this->ExchangeKeys(pOut))
				{
					return SSH_CLOSED;
				}
				break;
			default:
				return SSH_RECEIVED;
		}
	}
}

//Waits for this message of a key exchange. In the first one of a strict client, there can be no others.
bool SshTransport::ReadKeyMessage(byte uMessage, SshReader *pOut)
{
	for(;;)
	{
		const uint uResult = this->ReadPacket(pOut, SETUP_TIMEOUT);
		if(uResult != SSH_RECEIVED)
		{
			return (uResult == SSH_TIMEOUT) ? this->Fail("it did not answer") : false;
		}
		const byte uGot = pOut->pData[0];
		if(uGot == uMessage)
		{
			return true;
		}
		const bool bOther = uGot == SSH_IGNORE || uGot == SSH_DEBUG || uGot == SSH_UNIMPLEMENTED;
		if(!bOther || (this->bStrict && !this->bFirstDone))
		{
			return this->Fail("it sent another message during the key exchange");
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Is sName in a list like "one,two,three"? With pFirst, whether it is the first one too.
static bool InList(SshReader *pReader, const char *sName, bool *pFirst = NULL)
{
	uint uBytes;
	const char *pList = (const char *)pReader->String(&uBytes);
	const uint uName = strlen(sName);
	bool bFound = false;
	for(uint uStart = 0; uStart < uBytes && !bFound; )
	{
		uint uEnd = uStart;
		while(uEnd < uBytes && pList[uEnd] != ',')
		{
			uEnd++;
		}
		bFound = uEnd - uStart == uName && memcmp((void *)(pList + uStart), (void *)sName, uName) == 0;
		if(pFirst)
		{
			*pFirst = bFound && uStart == 0;
		}
		uStart = uEnd + 1;
	}
	return bFound;
}

//From now on, what other threads send waits until the key exchange is done.
bool SshTransport::SendKeyInit(void)
{
	MutexGuard Guard(&this->SendLock);
	this->bExchanging = true;
	this->SendAllowed.Reset();

	SshWriter Init(this->OurInit, sizeof(this->OurInit));
	byte Cookie[COOKIE_SIZE];
	GetRandomBytes(Cookie, sizeof(Cookie));
	Init.Start(SSH_KEXINIT);
	Init.Bytes(Cookie, sizeof(Cookie));
	Init.Text(this->bFirstDone ? KEX_NAME "," KEX_OLD_NAME : KEX_NAME "," KEX_OLD_NAME "," STRICT_SERVER);
	Init.Text(HOST_KEY_NAME);
	Init.Text(CIPHER_NAME);	//To the server, and to the client.
	Init.Text(CIPHER_NAME);
	Init.Text(MAC_NAME);
	Init.Text(MAC_NAME);
	Init.Text("none");		//Compression
	Init.Text("none");
	Init.Text("");			//Languages
	Init.Text("");
	Init.Byte(false);		//No guess follows.
	Init.Number(0);
	this->uOurInit = Init.uUsed;
	return this->SendPacket(&Init);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A key is the hash of what only the two sides know, of the whole key exchange, and of a letter for what the key is for.
void SshTransport::MakeKeys(byte cLetter, const byte *pSecretNumber, uint uSecretBytes, const byte *pHash, byte *pOut)
{
	Sha256 Hash;
	Hash.Add(pSecretNumber, uSecretBytes);
	Hash.Add(pHash, SHA256_SIZE);
	Hash.Add(&cLetter, 1);
	Hash.Add(this->SessionHash, SHA256_SIZE);
	Hash.Finish(pOut);

	//One hash is not enough: the next one is of the bytes so far.
	Hash.Start();
	Hash.Add(pSecretNumber, uSecretBytes);
	Hash.Add(pHash, SHA256_SIZE);
	Hash.Add(pOut, SHA256_SIZE);
	Hash.Finish(pOut + SHA256_SIZE);
}

//Adds it to the hash as a string of SSH.
static void AddString(Sha256 *pHash, const void *pData, uint uBytes)
{
	const byte Length[4] = { (byte)(uBytes >> 24), (byte)(uBytes >> 16), (byte)(uBytes >> 8), (byte)uBytes };
	pHash->Add(Length, sizeof(Length));
	pHash->Add(pData, uBytes);
}

bool SshTransport::ExchangeKeys(SshReader *pClientInit)
{
	if(!this->uOurInit && !this->SendKeyInit())
	{
		return false;
	}

	//The hash that both sides sign: everything that was sent in the open, so that nobody can have changed it.
	Sha256 Exchange;
	AddString(&Exchange, this->sClientVersion, strlen(this->sClientVersion));
	AddString(&Exchange, SERVER_VERSION, strlen(SERVER_VERSION));
	AddString(&Exchange, pClientInit->pData, pClientInit->uLeft);
	AddString(&Exchange, this->OurInit, this->uOurInit);

	pClientInit->Bytes(1 + COOKIE_SIZE);
	SshReader KexList = *pClientInit;
	SshReader OldList = *pClientInit;
	SshReader StrictList = *pClientInit;
	bool bFirstKex, bFirstHostKey;
	const bool bKex = InList(&KexList, KEX_NAME, &bFirstKex) || InList(&OldList, KEX_OLD_NAME);
	if(!this->bFirstDone)
	{
		this->bStrict = InList(&StrictList, STRICT_CLIENT);
		if(this->bStrict && this->uReceiveNumber != 1)
		{
			return this->Fail("it sent another message before the key exchange");
		}
	}
	if(!bKex)
	{
		return this->Fail("it does not know the key exchange " KEX_NAME);
	}
	uint uSkipped;
	pClientInit->String(&uSkipped);
	if(!InList(pClientInit, HOST_KEY_NAME, &bFirstHostKey))
	{
		return this->Fail("it does not know host keys of " HOST_KEY_NAME);
	}
	const bool bCiphers = InList(pClientInit, CIPHER_NAME) & InList(pClientInit, CIPHER_NAME); //Reads both.
	if(!bCiphers)
	{
		return this->Fail("it does not know the encryption " CIPHER_NAME);
	}
	pClientInit->String(&uSkipped); //The seals, which this encryption does itself.
	pClientInit->String(&uSkipped);
	const bool bPlain = InList(pClientInit, "none") & InList(pClientInit, "none");
	if(!bPlain)
	{
		return this->Fail("it only wants compression");
	}
	pClientInit->String(&uSkipped); //Languages
	pClientInit->String(&uSkipped);
	const bool bGuess = pClientInit->Byte() != 0;
	if(pClientInit->bBad)
	{
		return this->Fail("its list of algorithms is not complete");
	}

	//The client can have sent its key already, for the algorithm that it guessed. A wrong one is not used.
	SshReader Reader;
	if(bGuess && !(bFirstKex && bFirstHostKey) && !this->ReadKeyMessage(SSH_KEX_ECDH_INIT, &Reader))
	{
		return false;
	}
	if(!this->ReadKeyMessage(SSH_KEX_ECDH_INIT, &Reader))
	{
		return false;
	}
	uint uClientKey;
	Reader.Byte();
	const byte *pClientKey = Reader.String(&uClientKey);
	byte Secret[CURVE25519_SIZE];
	byte Public[CURVE25519_SIZE];
	byte Shared[CURVE25519_SIZE];
	Curve25519::MakeKeys(Public, Secret);
	if(uClientKey != CURVE25519_SIZE || !Curve25519::GetSecret(Secret, pClientKey, Shared))
	{
		return this->Fail("its key is not valid");
	}
	WipeBytes(Secret, sizeof(Secret));

	byte HostKeyMemory[128];
	SshWriter HostKey(HostKeyMemory, sizeof(HostKeyMemory));
	HostKey.Text(HOST_KEY_NAME);
	HostKey.String(this->pHostKey + ED25519_SECRET_KEY - ED25519_PUBLIC_KEY, ED25519_PUBLIC_KEY);
	byte SharedMemory[64];
	SshWriter SharedNumber(SharedMemory, sizeof(SharedMemory));
	SharedNumber.BigNumber(Shared, sizeof(Shared));

	byte Hash[SHA256_SIZE];
	AddString(&Exchange, HostKey.pData, HostKey.uUsed);
	AddString(&Exchange, pClientKey, uClientKey);
	AddString(&Exchange, Public, sizeof(Public));
	Exchange.Add(SharedNumber.pData, SharedNumber.uUsed);
	Exchange.Finish(Hash);
	if(!this->bFirstDone)
	{
		memcpy(this->SessionHash, Hash, sizeof(Hash));
	}

	byte Signature[ED25519_SIGNATURE];
	if(!Ed25519::Sign(this->pHostKey, Hash, sizeof(Hash), Signature))
	{
		return this->Fail("there is no memory");
	}
	byte SignatureMemory[128];
	SshWriter Signed(SignatureMemory, sizeof(SignatureMemory));
	Signed.Text(HOST_KEY_NAME);
	Signed.String(Signature, sizeof(Signature));
	SshMessage Reply(SSH_KEX_ECDH_REPLY);
	Reply.String(HostKey.pData, HostKey.uUsed);
	Reply.String(Public, sizeof(Public));
	Reply.String(Signed.pData, Signed.uUsed);

	byte NewReceiveKeys[SSH_KEYS_SIZE];
	this->MakeKeys('C', SharedNumber.pData, SharedNumber.uUsed, Hash, NewReceiveKeys);
	{
		MutexGuard Guard(&this->SendLock);
		SshMessage NewKeys(SSH_NEWKEYS);
		if(!this->SendPacket(&Reply) || !this->SendPacket(&NewKeys))
		{
			return false;
		}
		this->MakeKeys('D', SharedNumber.pData, SharedNumber.uUsed, Hash, this->SendKeys);
		this->bSendKeys = true;
		this->uSendNumber = this->bStrict ? 0 : this->uSendNumber;
	}
	WipeBytes(Shared, sizeof(Shared));
	WipeBytes(SharedMemory, sizeof(SharedMemory));

	if(!this->ReadKeyMessage(SSH_NEWKEYS, &Reader))
	{
		return false;
	}
	memcpy(this->ReceiveKeys, NewReceiveKeys, sizeof(NewReceiveKeys));
	WipeBytes(NewReceiveKeys, sizeof(NewReceiveKeys));
	this->bReceiveKeys = true;
	this->uReceiveNumber = this->bStrict ? 0 : this->uReceiveNumber;
	this->bFirstDone = true;
	this->uOurInit = 0;

	MutexGuard Guard(&this->SendLock);
	this->bExchanging = false;
	this->SendAllowed.Set();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
