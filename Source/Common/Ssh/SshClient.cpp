////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SSHCLIENT_CPP_
#define _SSH_SSHCLIENT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SshClient.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "SshKeys.h"
#include "SshClient.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONNECT_TIMEOUT		15000
#define LOGIN_TIMEOUT		60000	//A server lets one wait after a wrong password.
#define ANSWER_TIMEOUT		30000
#define ALIVE_INTERVAL		30000	//Milliseconds of silence before the server is asked if it is still there.
#define ALIVE_TRIES			3
#define CLOSE_TIMEOUT		2000

#define MAX_QUESTIONS		16
#define ANSWER_SIZE			256

#define ANSWER_NONE			0
#define ANSWER_GOOD			1
#define ANSWER_BAD			2

#define REFUSED_FORBIDDEN	1

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SshClient::SshClient(void)
{
	memset(&this->Lock, 0, sizeof(this->Lock));
	memset(&this->WindowOpen, 0, sizeof(this->WindowOpen));
	this->pUser = NULL;
	this->pReceiver = NULL;
	this->sUserName[0] = '\0';
	this->sMethods[0] = '\0';
	this->sError[0] = '\0';
	this->sSignal[0] = '\0';
	this->uThread = GetThreadId();
	this->uLastHeard = 0;
	this->uAlive = 0;
	this->uWindow = 0;
	this->uMaxData = SSH_MAX_DATA;
	this->uServerNumber = 0;
	this->uOurWindow = 0;
	this->uTaken = 0;
	this->bEnded = false;
	this->bChannelOpen = false;
	this->bChannelClosed = false;
	this->uAnswer = ANSWER_NONE;
	this->iExitCode = SSH_NO_EXIT_CODE;
}

SshClient::~SshClient(void)
{
	this->Close();
}

bool SshClient::Fail(const char *sFormat, ...)
{
	va_list Arguments;
	va_start(Arguments, sFormat);
	vsnprintf(this->sError, sizeof(this->sError), sFormat, Arguments);
	va_end(Arguments);
	return false;
}

const char *SshClient::Error(void)
{
	if(Keyboard::KillCommand())
	{
		return "It was stopped";
	}
	if(!*this->sError)
	{
		if(*this->Transport.Error())
		{
			this->Fail("The connection ended: %s", this->Transport.Error());
		}
		else if(*this->Transport.PeerReason())
		{
			this->Fail("The server ended the connection: %s", this->Transport.PeerReason());
		}
		else{
			this->Fail("The server ended the connection");
		}
	}
	return this->sError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SshClient::Connect(const char *sHost, uint uPort)
{
	uint uIp;
	char sIp[IP_TEXT_SIZE];
	if(!Network::Resolve(sHost, &uIp))
	{
		return this->Fail("Could not find %s", sHost);
	}
	Network::FormatIp(uIp, sIp);
	if(!this->Transport.Connection.Connect(uIp, uPort, CONNECT_TIMEOUT))
	{
		return this->Fail("Could not connect to %s, port %u", sIp, uPort);
	}
	this->uLastHeard = GetTickCount();
	return this->Transport.OpenClient();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Logging in:

uint SshClient::ReadAnswer(SshReader *pOut)
{
	for(;;)
	{
		const uint uResult = this->Transport.Receive(pOut, LOGIN_TIMEOUT);
		if(uResult != SSH_RECEIVED)
		{
			if(uResult == SSH_TIMEOUT)
			{
				this->Fail("The server did not answer");
			}
			this->bEnded = true;
			return SSH_CLOSED;
		}
		if(pOut->pData[0] != SSH_USERAUTH_BANNER)
		{
			return SSH_RECEIVED;
		}
		pOut->Byte();
		char *sText = pOut->TakeText();
		if(sText && this->pUser)
		{
			this->pUser->OnText(sText);
		}
		free(sText);
	}
}

void SshClient::StartRequest(SshWriter *pOut, const char *sMethod)
{
	pOut->Text(this->sUserName);
	pOut->Text(SSH_SERVICE_CHANNELS);
	pOut->Text(sMethod);
}

uint SshClient::FinishLogin(void)
{
	SshReader Reader;
	if(this->ReadAnswer(&Reader) != SSH_RECEIVED)
	{
		return SSH_LOGIN_ENDED;
	}
	switch(Reader.Byte())
	{
		case SSH_USERAUTH_SUCCESS:
			return SSH_LOGIN_DONE;
		case SSH_USERAUTH_FAILURE:
			Reader.Text(this->sMethods, sizeof(this->sMethods));
			return SSH_LOGIN_FAILED;
		case SSH_USERAUTH_PK_OK: //Or a wish for a new password, which has the same number.
			this->Fail("The server wants a new password, set it there first");
			break;
		default:
			this->Fail("The server sent something else than an answer to the login");
			break;
	}
	this->Close();
	return SSH_LOGIN_ENDED;
}

//The method "none" gives the list of the others.
uint SshClient::StartLogin(const char *sUserName, SshUser *pUser)
{
	SshReader Reader;
	strncpy(this->sUserName, sUserName, sizeof(this->sUserName) - 1);
	this->sUserName[sizeof(this->sUserName) - 1] = '\0';
	this->pUser = pUser;
	SshMessage Service(SSH_SERVICE_REQUEST);
	Service.Text(SSH_SERVICE_LOGIN);
	if(!this->Transport.Send(&Service) || this->ReadAnswer(&Reader) != SSH_RECEIVED)
	{
		return SSH_LOGIN_ENDED;
	}
	if(Reader.Byte() != SSH_SERVICE_ACCEPT)
	{
		this->Fail("The server does not let anybody log in");
		this->Close();
		return SSH_LOGIN_ENDED;
	}
	SshMessage Request(SSH_USERAUTH_REQUEST);
	this->StartRequest(&Request, "none");
	return this->Transport.Send(&Request) ? this->FinishLogin() : SSH_LOGIN_ENDED;
}

bool SshClient::CanUse(const char *sMethod) const
{
	const uint uLength = strlen(sMethod);
	for(const char *sNext = this->sMethods; *sNext;)
	{
		if(strncmp(sNext, sMethod, uLength) == 0 && (sNext[uLength] == ',' || !sNext[uLength]))
		{
			return true;
		}
		while(*sNext && *sNext++ != ',');
	}
	return false;
}

//What is signed starts with the number of this connection, so that the signature is of no use for another one.
uint SshClient::TryKey(const byte *pSecretKey)
{
	byte Blob[SSH_KEY_BLOB];
	byte Signature[ED25519_SIGNATURE];
	byte SignedMemory[128];
	byte Memory[1024];
	SshWriter Signed(Memory, sizeof(Memory));
	SshKeys::MakeBlob(SshKeys::PublicOf(pSecretKey), Blob);
	Signed.String(this->Transport.SessionId(), SHA256_SIZE);
	const uint uStart = Signed.uUsed;
	Signed.Byte(SSH_USERAUTH_REQUEST);
	this->StartRequest(&Signed, "publickey");
	Signed.Byte(true); //With a signature.
	Signed.Text(SSH_KEY_TYPE);
	Signed.String(Blob, sizeof(Blob));
	if(Signed.bFull || !Ed25519::Sign(pSecretKey, Signed.pData, Signed.uUsed, Signature))
	{
		return SSH_LOGIN_FAILED;
	}
	SshWriter Answer(SignedMemory, sizeof(SignedMemory));
	Answer.Text(SSH_KEY_TYPE);
	Answer.String(Signature, sizeof(Signature));
	SshMessage Request(SSH_USERAUTH_REQUEST);
	Request.Bytes(Signed.pData + uStart + 1, Signed.uUsed - uStart - 1);
	Request.String(Answer.pData, Answer.uUsed);
	return this->Transport.Send(&Request) ? this->FinishLogin() : SSH_LOGIN_ENDED;
}

uint SshClient::TryPassword(const char *sPassword)
{
	SshMessage Request(SSH_USERAUTH_REQUEST);
	this->StartRequest(&Request, "password");
	Request.Byte(false); //It is not a new one.
	Request.Text(sPassword);
	const bool bSent = this->Transport.Send(&Request);
	WipeBytes(Request.pData, Request.uUsed);
	return bSent ? this->FinishLogin() : SSH_LOGIN_ENDED;
}

//RFC 4256. There can be several rounds, also some without a question.
uint SshClient::TryQuestions(void)
{
	SshMessage Request(SSH_USERAUTH_REQUEST);
	this->StartRequest(&Request, "keyboard-interactive");
	Request.Text(""); //The language.
	Request.Text(""); //The server chooses the kind.
	if(!this->Transport.Send(&Request))
	{
		return SSH_LOGIN_ENDED;
	}
	for(;;)
	{
		SshReader Reader;
		if(this->ReadAnswer(&Reader) != SSH_RECEIVED)
		{
			return SSH_LOGIN_ENDED;
		}
		const byte uMessage = Reader.Byte();
		if(uMessage == SSH_USERAUTH_SUCCESS)
		{
			return SSH_LOGIN_DONE;
		}
		if(uMessage != SSH_USERAUTH_QUESTIONS)
		{
			if(uMessage == SSH_USERAUTH_FAILURE)
			{
				Reader.Text(this->sMethods, sizeof(this->sMethods));
				return SSH_LOGIN_FAILED;
			}
			this->Fail("The server sent something else than a question");
			this->Close();
			return SSH_LOGIN_ENDED;
		}

		for(uint uText = 0; uText < 2; uText++) //A title, and an explanation.
		{
			char *sText = Reader.TakeText();
			if(sText && *sText)
			{
				this->pUser->OnText(sText);
			}
			free(sText);
		}
		uint uLanguage;
		Reader.String(&uLanguage);
		const uint uCount = Reader.Number();
		if(Reader.bBad || uCount > MAX_QUESTIONS)
		{
			this->Fail("The server sent questions that are not valid");
			this->Close();
			return SSH_LOGIN_ENDED;
		}
		byte *pMemory = (byte *)malloc(SSH_MAX_PAYLOAD);
		if(!pMemory)
		{
			return SSH_LOGIN_FAILED;
		}
		SshWriter Answers(pMemory, SSH_MAX_PAYLOAD);
		Answers.Start(SSH_USERAUTH_ANSWERS);
		Answers.Number(uCount);
		bool bGood = true;
		for(uint uQuestion = 0; uQuestion < uCount && bGood; uQuestion++)
		{
			char sAnswer[ANSWER_SIZE];
			char *sQuestion = Reader.TakeText();
			const bool bShow = Reader.Byte() != 0;
			bGood = this->pUser->OnQuestion(sQuestion ? sQuestion : "", bShow, sAnswer, sizeof(sAnswer));
			Answers.Text(bGood ? sAnswer : "");
			WipeBytes(sAnswer, sizeof(sAnswer));
			free(sQuestion);
		}
		const bool bSent = bGood && this->Transport.Send(&Answers);
		WipeBytes(pMemory, Answers.uUsed);
		free(pMemory);
		if(!bSent)
		{
			this->Close();
			return SSH_LOGIN_ENDED;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The channel:

bool SshClient::OpenChannel(SshReceiver *pReceiver, uint uWindow)
{
	this->pReceiver = pReceiver;
	this->uOurWindow = uWindow;
	this->uThread = GetThreadId();
	SshMessage Open(SSH_CHANNEL_OPEN);
	Open.Text("session");
	Open.Number(0); //There is only one.
	Open.Number(uWindow);
	Open.Number(SSH_MAX_DATA);
	return this->AskChannel(&Open);
}

bool SshClient::AskChannel(const SshWriter *pRequest)
{
	const uint uStart = GetTickCount();
	this->uAnswer = ANSWER_NONE;
	if(!this->Transport.Send(pRequest))
	{
		return false;
	}
	while(this->uAnswer == ANSWER_NONE)
	{
		if(this->Process(ANSWER_TIMEOUT) == SSH_CLOSED)
		{
			return false;
		}
		if(this->uAnswer == ANSWER_NONE && GetTickCount() - uStart >= ANSWER_TIMEOUT)
		{
			return this->Fail("The server did not answer");
		}
	}
	return this->uAnswer == ANSWER_GOOD;
}

//For the terminal there are no modes: those of the server are right for one of today.
bool SshClient::AskTerminal(const char *sType, uint uColumns, uint uRows)
{
	SshMessage Request(SSH_CHANNEL_REQUEST);
	Request.Number(this->uServerNumber);
	Request.Text("pty-req");
	Request.Byte(true);
	Request.Text(sType);
	Request.Number(uColumns);
	Request.Number(uRows);
	Request.Number(0); //In pixels.
	Request.Number(0);
	Request.String("", 1); //Only the end of the modes.
	return this->AskChannel(&Request) || (!this->HasEnded() && this->Fail("The server gives nobody a terminal"));
}

bool SshClient::Run(const char *sCommand)
{
	const uint uSize = strlen(sCommand) + 64;
	byte *pMemory = (byte *)malloc(uSize);
	if(!pMemory)
	{
		return this->Fail("There is not enough memory");
	}
	SshWriter Request(pMemory, uSize);
	Request.Start(SSH_CHANNEL_REQUEST);
	Request.Number(this->uServerNumber);
	Request.Text(*sCommand ? "exec" : "shell");
	Request.Byte(true);
	if(*sCommand)
	{
		Request.Text(sCommand);
	}
	const bool bGood = this->AskChannel(&Request);
	free(pMemory);
	return bGood || (!this->HasEnded() && this->Fail("The server does not start that"));
}

bool SshClient::StartSubsystem(const char *sName)
{
	SshMessage Request(SSH_CHANNEL_REQUEST);
	Request.Number(this->uServerNumber);
	Request.Text("subsystem");
	Request.Byte(true);
	Request.Text(sName);
	return this->AskChannel(&Request) || (!this->HasEnded() && this->Fail("The server has no %s", sName));
}

bool SshClient::SendEnd(void)
{
	SshMessage End(SSH_CHANNEL_EOF);
	End.Number(this->uServerNumber);
	return this->Transport.Send(&End);
}

bool SshClient::Send(const void *pData, uint uBytes)
{
	const byte *pNext = (const byte *)pData;
	byte *pMemory = (byte *)malloc(SSH_MAX_PAYLOAD);
	bool bGood = pMemory != NULL;
	while(uBytes > 0 && bGood)
	{
		uint uPart;
		{
			MutexGuard Guard(&this->Lock);
			uPart = (uBytes < this->uWindow) ? uBytes : this->uWindow;
			uPart = (uPart < this->uMaxData) ? uPart : this->uMaxData;
			this->uWindow -= uPart;
			if(uPart == 0)
			{
				this->WindowOpen.Reset();
			}
		}
		if(this->HasEnded())
		{
			bGood = false;
		}
		else if(uPart == 0)
		{
			if(GetThreadId() == this->uThread)
			{
				bGood = this->Process(ANSWER_TIMEOUT) != SSH_CLOSED;
			}
			else{
				this->WindowOpen.Wait(ALIVE_INTERVAL);
				bGood = !Keyboard::KillCommand();
			}
		}
		else{
			SshWriter Message(pMemory, SSH_MAX_PAYLOAD);
			Message.Start(SSH_CHANNEL_DATA);
			Message.Number(this->uServerNumber);
			Message.String(pNext, uPart);
			bGood = this->Transport.Send(&Message);
			pNext += uPart;
			uBytes -= uPart;
		}
	}
	free(pMemory);
	return bGood;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint SshClient::Process(uint uTimeout)
{
	SshReader Message;
	if(this->HasEnded())
	{
		return SSH_CLOSED;
	}
	const uint uResult = this->Transport.Receive(&Message, uTimeout);
	if(uResult == SSH_RECEIVED)
	{
		this->uLastHeard = GetTickCount();
		this->uAlive = 0;
		this->Handle(&Message);
		return this->HasEnded() ? SSH_CLOSED : SSH_RECEIVED;
	}
	if(uResult == SSH_CLOSED)
	{
		this->bEnded = true;
		this->WindowOpen.Set();
		return SSH_CLOSED;
	}
	if(GetTickCount() - this->uLastHeard >= ALIVE_INTERVAL)
	{
		//The server does not know this request, but has to answer it.
		SshMessage Alive(SSH_GLOBAL_REQUEST);
		Alive.Text("keepalive@openssh.com");
		Alive.Byte(true);
		this->uLastHeard = GetTickCount();
		if(++this->uAlive > ALIVE_TRIES || !this->Transport.Send(&Alive))
		{
			this->Fail("The server does not answer any more");
			this->Close();
			return SSH_CLOSED;
		}
	}
	return SSH_TIMEOUT;
}

void SshClient::Handle(SshReader *pMessage)
{
	const byte uMessage = pMessage->Byte();
	uint uSkipped;
	switch(uMessage)
	{
		case SSH_GLOBAL_REQUEST:
			pMessage->String(&uSkipped);
			if(pMessage->Byte())
			{
				SshMessage No(SSH_REQUEST_FAILURE);
				this->Transport.Send(&No);
			}
			return;
		case SSH_REQUEST_SUCCESS: //To the question if it is still there.
		case SSH_REQUEST_FAILURE:
			return;
		case SSH_CHANNEL_OPEN: //Only for things that were not asked for, like X11.
		{
			pMessage->String(&uSkipped);
			SshMessage Refuse(SSH_CHANNEL_REFUSE);
			Refuse.Number(pMessage->Number());
			Refuse.Number(REFUSED_FORBIDDEN);
			Refuse.Text("Nobody asked for that.");
			Refuse.Text("");
			this->Transport.Send(&Refuse);
			return;
		}
	}
	if(uMessage < SSH_CHANNEL_CONFIRM || uMessage > SSH_CHANNEL_FAILURE)
	{
		SshMessage Unknown(SSH_UNIMPLEMENTED);
		Unknown.Number(0);
		this->Transport.Send(&Unknown);
		return;
	}
	const bool bOpening = uMessage == SSH_CHANNEL_CONFIRM || uMessage == SSH_CHANNEL_REFUSE;
	if(pMessage->Number() != 0 || pMessage->bBad || bOpening == this->bChannelOpen)
	{
		this->Transport.Disconnect(SSH_REASON_PROTOCOL, "There is no such channel.");
		this->Fail("The server sent something for a channel that there is not");
		this->Close();
		return;
	}
	switch(uMessage)
	{
		case SSH_CHANNEL_CONFIRM:
		{
			this->uServerNumber = pMessage->Number();
			MutexGuard Guard(&this->Lock);
			this->uWindow = pMessage->Number();
			const uint uMax = pMessage->Number();
			this->uMaxData = (uMax < SSH_MAX_DATA) ? uMax : SSH_MAX_DATA;
			this->bChannelOpen = true;
			this->uAnswer = ANSWER_GOOD;
			break;
		}
		case SSH_CHANNEL_REFUSE:
		{
			char sWhy[256];
			pMessage->Number();
			pMessage->Text(sWhy, sizeof(sWhy));
			SshTransport::MakePrintable(sWhy);
			this->Fail("The server refused: %s", sWhy);
			this->uAnswer = ANSWER_BAD;
			break;
		}
		case SSH_CHANNEL_WINDOW:
		{
			const uint uMore = pMessage->Number();
			MutexGuard Guard(&this->Lock);
			this->uWindow = (this->uWindow + uMore >= this->uWindow) ? this->uWindow + uMore : 0xFFFFFFFFu;
			this->WindowOpen.Set();
			break;
		}
		case SSH_CHANNEL_DATA:
			this->TakeData(pMessage, false);
			break;
		case SSH_CHANNEL_EXTRA_DATA:
			pMessage->Number(); //There is only one kind.
			this->TakeData(pMessage, true);
			break;
		case SSH_CHANNEL_REQUEST:
			this->OnRequest(pMessage);
			break;
		case SSH_CHANNEL_SUCCESS:
			this->uAnswer = ANSWER_GOOD;
			break;
		case SSH_CHANNEL_FAILURE:
			this->uAnswer = ANSWER_BAD;
			break;
		case SSH_CHANNEL_CLOSE:
		{
			SshMessage Close(SSH_CHANNEL_CLOSE);
			Close.Number(this->uServerNumber);
			this->Transport.Send(&Close);
			this->bChannelClosed = true;
			this->WindowOpen.Set();
			break;
		}
	}
}

//The server is only told about half a window or more, not about every byte.
void SshClient::TakeData(SshReader *pMessage, bool bErrors)
{
	uint uBytes;
	const byte *pData = pMessage->String(&uBytes);
	this->pReceiver->OnData(pData, uBytes, bErrors);
	this->uTaken += uBytes;
	if(this->uTaken >= this->uOurWindow / 2)
	{
		SshMessage More(SSH_CHANNEL_WINDOW);
		More.Number(this->uServerNumber);
		More.Number(this->uTaken);
		this->uTaken = 0;
		this->Transport.Send(&More);
	}
}

void SshClient::OnRequest(SshReader *pMessage)
{
	char sType[64];
	pMessage->Text(sType, sizeof(sType));
	const bool bAnswer = pMessage->Byte() != 0;
	bool bKnown = true;
	if(strcmp(sType, "exit-status") == 0)
	{
		this->iExitCode = (int)pMessage->Number();
	}
	else if(strcmp(sType, "exit-signal") == 0)
	{
		pMessage->Text(this->sSignal, sizeof(this->sSignal));
		SshTransport::MakePrintable(this->sSignal);
	}
	else{
		bKnown = false;
	}
	if(bAnswer)
	{
		SshMessage Answer(bKnown ? SSH_CHANNEL_SUCCESS : SSH_CHANNEL_FAILURE);
		Answer.Number(this->uServerNumber);
		this->Transport.Send(&Answer);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SshClient::Disconnect(void)
{
	if(this->bChannelOpen && !this->HasEnded())
	{
		SshMessage Close(SSH_CHANNEL_CLOSE);
		Close.Number(this->uServerNumber);
		this->Transport.Send(&Close);
		const uint uStart = GetTickCount();
		while(this->Process(CLOSE_TIMEOUT) == SSH_RECEIVED && GetTickCount() - uStart < CLOSE_TIMEOUT);
	}
	if(!this->bEnded)
	{
		this->Transport.Disconnect(SSH_REASON_BY_APP, "Bye.");
	}
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
