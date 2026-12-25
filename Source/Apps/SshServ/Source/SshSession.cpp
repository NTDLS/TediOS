////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHSESSION_CPP_
#define _SSHSERV_SSHSESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SshSession.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "SshServer.h"
#include "SshSession.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PASSWORDS		6		//Wrong ones, then the connection ends.
#define MAX_KEYS			32		//A client offers all that it has, one after the other.
#define ALIVE_INTERVAL		60000	//Milliseconds of silence before the client is asked if it is still there.
#define ALIVE_TRIES			3

#define KEY_TYPE			"ssh-ed25519"
#define SERVICE_LOGIN		"ssh-userauth"
#define SERVICE_CHANNELS	"ssh-connection"

//Why a channel was refused:
#define REFUSED_FORBIDDEN	1
#define REFUSED_TOO_MANY	4

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SshSession::SshSession(void)
{
	this->pServer = NULL;
	this->uIp = 0;
	this->sPeer[0] = '\0';
	this->sUser[0] = '\0';
	memset(this->Channels, 0, sizeof(this->Channels));
	this->uThread = 0;
	this->uFinished = 0;
}

SshSession::~SshSession(void)
{
	this->CloseChannels();
}

//The text can have parts that the client sent: what is not a character that can be printed becomes a question mark.
void SshSession::Log(const char *sFormat, ...)
{
	char sText[700];
	va_list Arguments;
	snprintf(sText, sizeof(sText), "%s ", this->sPeer);
	const uint uStart = strlen(sText);
	va_start(Arguments, sFormat);
	vsnprintf(sText + uStart, sizeof(sText) - uStart, sFormat, Arguments);
	va_end(Arguments);
	for(char *sChar = sText; *sChar; sChar++)
	{
		*sChar = (*sChar >= ' ' && *sChar < 127) ? *sChar : '?';
	}
	this->pServer->Log(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int SshSession::ThreadProc(void *pArgument)
{
	SshSession *pSession = (SshSession *)pArgument;
	pSession->Run();
	pSession->Transport.Close();
	AtomicSwap(&pSession->uFinished, 1); //Now the server may free it.
	return 0;
}

void SshSession::Run(void)
{
	SYSNETPEER Peer;
	char sIp[IP_TEXT_SIZE];
	memset(&Peer, 0, sizeof(Peer));
	this->Transport.Connection.GetPeer(&Peer);
	this->uIp = Peer.uRemoteIp;
	Network::FormatIp(Peer.uRemoteIp, sIp);
	snprintf(this->sPeer, sizeof(this->sPeer), "%s:%u", sIp, Peer.uRemotePort);

	if(!this->Transport.Open(this->pServer->Settings()->HostKey()))
	{
		const char *sWhy = this->Transport.Error();
		if(*sWhy)
		{
			this->Transport.Disconnect(SSH_REASON_KEY_EXCHANGE, sWhy);
		}
		this->Log("did not connect: %s", *sWhy ? sWhy : "it went away");
		return;
	}
	if(!this->Login())
	{
		return;
	}
	this->Serve();
	this->CloseChannels();
	this->Log("disconnected%s%s", *this->Transport.Error() ? ": " : "", this->Transport.Error());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SshSession::Login(void)
{
	const SshSettings *pSettings = this->pServer->Settings();
	const uint uStart = GetTickCount();
	uint uPasswords = 0;
	uint uKeys = 0;
	SshReader Reader;
	for(;;)
	{
		const uint uPassed = GetTickCount() - uStart;
		const uint uResult = (uPassed < pSettings->uLoginTime) ? this->Transport.Receive(&Reader, pSettings->uLoginTime - uPassed)
			: SSH_TIMEOUT;
		if(uResult != SSH_RECEIVED)
		{
			if(uResult == SSH_TIMEOUT)
			{
				this->Transport.Disconnect(SSH_REASON_BY_APP, "Logging in took too long.");
			}
			this->Log("did not log in: %s", (uResult == SSH_TIMEOUT) ? "it took too long"
				: *this->Transport.Error() ? this->Transport.Error() : "it went away");
			return false;
		}

		const byte uMessage = Reader.Byte();
		if(uMessage == SSH_SERVICE_REQUEST)
		{
			if(!Reader.Is(SERVICE_LOGIN))
			{
				this->Transport.Disconnect(SSH_REASON_SERVICE, "Log in first.");
				return false;
			}
			SshMessage Accept(SSH_SERVICE_ACCEPT);
			Accept.Text(SERVICE_LOGIN);
			this->Transport.Send(&Accept);
			continue;
		}
		if(uMessage != SSH_USERAUTH_REQUEST)
		{
			this->Transport.Disconnect(SSH_REASON_PROTOCOL, "Log in first.");
			this->Log("did not log in: it sent something else");
			return false;
		}

		char sMethod[32];
		Reader.Text(this->sUser, sizeof(this->sUser));
		const bool bService = Reader.Is(SERVICE_CHANNELS);
		Reader.Text(sMethod, sizeof(sMethod));
		bool bGood = false;
		bool bAnswered = false;
		if(bService && strcmp(sMethod, "password") == 0 && pSettings->bPasswordLogin)
		{
			bGood = this->TryPassword(&Reader);
			uPasswords += bGood ? 0 : 1;
		}
		else if(bService && strcmp(sMethod, "publickey") == 0 && pSettings->bKeyLogin)
		{
			bGood = this->TryKey(&Reader, &bAnswered);
			uKeys += bGood ? 0 : 1;
		}
		if(bGood)
		{
			SshMessage Success(SSH_USERAUTH_SUCCESS);
			return this->Transport.Send(&Success);
		}
		if(uPasswords >= MAX_PASSWORDS || uKeys >= MAX_KEYS)
		{
			this->Transport.Disconnect(SSH_REASON_NO_LOGIN, "Too many tries.");
			this->Log("did not log in: too many tries");
			return false;
		}
		if(!bAnswered)
		{
			SshMessage Failure(SSH_USERAUTH_FAILURE);
			Failure.Text((pSettings->bPasswordLogin && pSettings->bKeyLogin) ? "publickey,password"
				: pSettings->bKeyLogin ? "publickey" : "password");
			Failure.Byte(false); //No part of it was right.
			this->Transport.Send(&Failure);
		}
	}
}

bool SshSession::TryPassword(SshReader *pReader)
{
	char sPassword[SERVICE_MAX_PASSWORD + 1];
	const bool bChange = pReader->Byte() != 0; //To a new one, which can not be done here.
	const bool bText = pReader->Text(sPassword, sizeof(sPassword));
	const bool bGood = this->pServer->Password()->Check(this->uIp, (bText && !bChange) ? sPassword : "");
	WipeBytes(sPassword, sizeof(sPassword));
	this->Log(bGood ? "logged in as %s with the password" : "gave a wrong password as %s", this->sUser);
	return bGood;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//First the client asks if a key is good, and then it signs with that. What it signs starts with the number of this connection, so
//	that the signature can not be used for another one.
bool SshSession::TryKey(SshReader *pReader, bool *pAnswered)
{
	const bool bSigned = pReader->Byte() != 0;
	char sType[64];
	char sName[SESSION_NAME];
	uint uBlob;
	pReader->Text(sType, sizeof(sType));
	const byte *pBlob = pReader->String(&uBlob);
	if(strcmp(sType, KEY_TYPE) != 0)
	{
		return false; //A RSA key, for example. The client goes on with the next one.
	}
	SshReader Blob;
	uint uKey;
	Blob.Set(pBlob, uBlob);
	const bool bType = Blob.Is(KEY_TYPE);
	const byte *pKey = Blob.String(&uKey);
	if(!bType || uKey != ED25519_PUBLIC_KEY || !SshSettings::IsAuthorized(pKey, sName, sizeof(sName)))
	{
		return false;
	}
	if(!bSigned)
	{
		SshMessage Good(SSH_USERAUTH_PK_OK);
		Good.Text(sType);
		Good.String(pBlob, uBlob);
		*pAnswered = this->Transport.Send(&Good);
		return false;
	}

	uint uSignature, uBytes;
	const byte *pSignature = pReader->String(&uSignature);
	SshReader Signature;
	Signature.Set(pSignature, uSignature);
	const bool bSignatureType = Signature.Is(KEY_TYPE);
	const byte *pSign = Signature.String(&uBytes);

	byte Memory[512];
	SshWriter Signed(Memory, sizeof(Memory));
	Signed.String(this->Transport.SessionId(), SHA256_SIZE);
	Signed.Byte(SSH_USERAUTH_REQUEST);
	Signed.Text(this->sUser);
	Signed.Text(SERVICE_CHANNELS);
	Signed.Text("publickey");
	Signed.Byte(true);
	Signed.Text(sType);
	Signed.String(pBlob, uBlob);
	if(!bSignatureType || uBytes != ED25519_SIGNATURE || Signed.bFull
		|| !Ed25519::Verify(pKey, Signed.pData, Signed.uUsed, pSign))
	{
		this->Log("gave a wrong signature as %s", this->sUser);
		return false;
	}
	this->Log("logged in as %s with the key %s", this->sUser, *sName ? sName : "without a name");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SshSession::Serve(void)
{
	uint uSilent = 0;
	SshReader Reader;
	for(;;)
	{
		const uint uResult = this->Transport.Receive(&Reader, ALIVE_INTERVAL);
		if(uResult == SSH_CLOSED || this->pServer->Stopping())
		{
			return;
		}
		if(uResult == SSH_TIMEOUT)
		{
			//The client does not know this request, but has to answer it.
			SshMessage Alive(SSH_GLOBAL_REQUEST);
			Alive.Text("keepalive@openssh.com");
			Alive.Byte(true);
			if(++uSilent > ALIVE_TRIES || !this->Transport.Send(&Alive))
			{
				return;
			}
			continue;
		}
		uSilent = 0;

		const byte uMessage = Reader.Byte();
		if(uMessage == SSH_CHANNEL_OPEN)
		{
			this->OpenChannel(&Reader);
		}
		else if(uMessage == SSH_GLOBAL_REQUEST)
		{
			uint uName;
			Reader.String(&uName);
			if(Reader.Byte())
			{
				SshMessage No(SSH_REQUEST_FAILURE);
				this->Transport.Send(&No);
			}
		}
		else if(uMessage >= SSH_CHANNEL_WINDOW && uMessage <= SSH_CHANNEL_REQUEST)
		{
			const uint uNumber = Reader.Number();
			SshChannel *pChannel = (uNumber < SESSION_CHANNELS) ? this->Channels[uNumber] : NULL;
			if(!pChannel)
			{
				this->Transport.Disconnect(SSH_REASON_PROTOCOL, "There is no such channel.");
				return;
			}
			switch(uMessage)
			{
				case SSH_CHANNEL_WINDOW:
					pChannel->OnWindow(Reader.Number());
					break;
				case SSH_CHANNEL_DATA:
					pChannel->OnData(&Reader);
					break;
				case SSH_CHANNEL_REQUEST:
					pChannel->OnRequest(&Reader);
					break;
				case SSH_CHANNEL_EOF:
					pChannel->OnEnd();
					break;
				case SSH_CHANNEL_CLOSE:
					pChannel->OnClose();
					this->Channels[uNumber] = NULL;
					delete pChannel;
					break;
			}
		}
		else if(uMessage != SSH_REQUEST_SUCCESS && uMessage != SSH_REQUEST_FAILURE)
		{
			SshMessage Unknown(SSH_UNIMPLEMENTED);
			Unknown.Number(0);
			this->Transport.Send(&Unknown);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SshSession::OpenChannel(SshReader *pReader)
{
	const bool bSession = pReader->Is("session");
	const uint uClientNumber = pReader->Number();
	const uint uWindow = pReader->Number();
	const uint uMaxData = pReader->Number();
	uint uNumber = 0;
	while(uNumber < SESSION_CHANNELS && this->Channels[uNumber])
	{
		uNumber++;
	}
	if(!bSession || uNumber == SESSION_CHANNELS || uMaxData == 0)
	{
		SshMessage Refuse(SSH_CHANNEL_REFUSE);
		Refuse.Number(uClientNumber);
		Refuse.Number(bSession ? REFUSED_TOO_MANY : REFUSED_FORBIDDEN);
		Refuse.Text(bSession ? "There are too many channels." : "TediOS does not forward connections.");
		Refuse.Text("");
		this->Transport.Send(&Refuse);
		return;
	}
	this->Channels[uNumber] = new SshChannel(this, uNumber, uClientNumber, uWindow, uMaxData);
	SshMessage Confirm(SSH_CHANNEL_CONFIRM);
	Confirm.Number(uClientNumber);
	Confirm.Number(uNumber);
	Confirm.Number(CHANNEL_WINDOW);
	Confirm.Number(SSH_MAX_DATA); //Of one message.
	this->Transport.Send(&Confirm);
}

//First all of them stop, and what they still send fails, so that nothing waits for a client that is gone.
void SshSession::CloseChannels(void)
{
	for(uint uNumber = 0; uNumber < SESSION_CHANNELS; uNumber++)
	{
		if(this->Channels[uNumber])
		{
			this->Channels[uNumber]->Stop();
		}
	}
	this->Transport.Close();
	for(uint uNumber = 0; uNumber < SESSION_CHANNELS; uNumber++)
	{
		delete this->Channels[uNumber];
		this->Channels[uNumber] = NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
