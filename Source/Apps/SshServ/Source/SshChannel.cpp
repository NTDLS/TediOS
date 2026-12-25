////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHCHANNEL_CPP_
#define _SSHSERV_SSHCHANNEL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SshChannel.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "SshChannel.h"
#include "SshSession.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WAIT_TIME			100		//Milliseconds: how soon a channel sees that it has to stop, or that the terminal has another size.
#define KEY_WAIT			10		//While the application has not taken all keys.
#define DRAW_INTERVAL		10		//Changes of the screen within this time are sent together.
#define WINDOW_STEP			1024	//The client is only told about so many bytes or more.
#define READ_SIZE			16384
#define DATA_EXTRA			1		//The kind of extra data: errors.

#define MIN_COLUMNS			80		//Of the console. Applications of TediOS expect at least this.
#define MIN_ROWS			25
#define MAX_COLUMNS			240

#define EXIT_NOT_STARTED	126
#define EXIT_ENDED			255		//It crashed or was killed, so it has no exit code.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SshChannel::SshChannel(SshSession *pSession, uint uNumber, uint uClientNumber, uint uWindow, uint uMaxData)
{
	memset(&this->Lock, 0, sizeof(this->Lock));
	memset(&this->WindowOpen, 0, sizeof(this->WindowOpen));
	memset(&this->KeyLock, 0, sizeof(this->KeyLock));
	this->pSession = pSession;
	this->uNumber = uNumber;
	this->uClientNumber = uClientNumber;
	this->uWindow = uWindow;
	this->uMaxData = (uMaxData < SSH_MAX_DATA) ? uMaxData : SSH_MAX_DATA;
	this->bClosed = false;
	this->bCloseSent = false;
	this->bStop = false;
	this->uThread = 0;
	this->sArguments = NULL;
	this->bTerminal = false;
	this->uProcessId = 0;
	this->uColumns = MIN_COLUMNS;
	this->uRows = MIN_ROWS;
	this->uNewSize = 0;
	this->uFirstKey = 0;
	this->uKeyCount = 0;
	this->uClientWindow = CHANNEL_WINDOW;
	this->pInput = NULL;
	this->uFirstInput = 0;
	this->uInputBytes = 0;
	memset(&this->InputCame, 0, sizeof(this->InputCame));
	this->bInputEnded = false;
}

SshChannel::~SshChannel(void)
{
	this->Stop();
	if(this->uThread)
	{
		int iExitCode;
		while(WaitThread(this->uThread, WAIT_FOREVER, &iExitCode) == PROCESS_RUNNING)
		{
			Keyboard::KillCommand(false); //CTRL+C ends every wait until it is cleared. The server has seen it.
		}
	}
	free(this->pInput);
	free(this->sArguments);
}

void SshChannel::Stop(void)
{
	this->bStop = true;
	this->WindowOpen.Set();
	this->InputCame.Set();
	const uint uProcess = this->uProcessId;
	if(uProcess)
	{
		KillProcess(uProcess); //The thread stops waiting for it.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//To the client.

bool SshChannel::SendData(const void *pData, uint uBytes, bool bError)
{
	const byte *pNext = (const byte *)pData;
	byte *pMemory = (byte *)malloc(SSH_MAX_PAYLOAD);
	bool bGood = pMemory != NULL;
	while(uBytes > 0 && bGood)
	{
		uint uPart = 0;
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
		if(this->bStop)
		{
			bGood = false;
		}
		else if(uPart == 0)
		{
			this->WindowOpen.Wait(WAIT_TIME); //Until the client has read something.
		}
		else{
			SshWriter Message(pMemory, SSH_MAX_PAYLOAD);
			Message.Start(bError ? SSH_CHANNEL_EXTRA_DATA : SSH_CHANNEL_DATA);
			Message.Number(this->uClientNumber);
			if(bError)
			{
				Message.Number(DATA_EXTRA);
			}
			Message.String(pNext, uPart);
			bGood = this->pSession->Transport.Send(&Message);
			pNext += uPart;
			uBytes -= uPart;
		}
	}
	free(pMemory);
	return bGood;
}

void SshChannel::SendClose(void)
{
	{
		MutexGuard Guard(&this->Lock);
		if(this->bCloseSent)
		{
			return;
		}
		this->bCloseSent = true;
	}
	SshMessage Message(SSH_CHANNEL_CLOSE);
	Message.Number(this->uClientNumber);
	this->pSession->Transport.Send(&Message);
}

void SshChannel::Finish(uint uExitCode)
{
	if(this->bStop)
	{
		return;
	}
	SshMessage End(SSH_CHANNEL_EOF);
	End.Number(this->uClientNumber);
	this->pSession->Transport.Send(&End);
	SshMessage Status(SSH_CHANNEL_REQUEST);
	Status.Number(this->uClientNumber);
	Status.Text("exit-status");
	Status.Byte(false); //No answer.
	Status.Number(uExitCode);
	this->pSession->Transport.Send(&Status);
	this->SendClose();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//From the client.

void SshChannel::OnWindow(uint uBytes)
{
	MutexGuard Guard(&this->Lock);
	this->uWindow = (this->uWindow + uBytes >= this->uWindow) ? this->uWindow + uBytes : 0xFFFFFFFFu;
	this->WindowOpen.Set();
}

void SshChannel::OnEnd(void)
{
	this->bInputEnded = true;
	this->InputCame.Set();
}

void SshChannel::OnClose(void)
{
	this->Stop();
	this->SendClose();
	this->bClosed = true;
}

void SshChannel::OnRequest(SshReader *pReader)
{
	char sType[64];
	char sText[64];
	pReader->Text(sType, sizeof(sType));
	const bool bAnswer = pReader->Byte() != 0;
	bool bGood = false;
	if(strcmp(sType, "pty-req") == 0 && !this->uThread)
	{
		pReader->Text(sText, sizeof(sText)); //Which terminal it is. All of today know the sequences that are used.
		this->uColumns = pReader->Number();
		this->uRows = pReader->Number();
		this->uColumns = this->uColumns ? this->uColumns : MIN_COLUMNS; //A client without a window says 0.
		this->uRows = this->uRows ? this->uRows : MIN_ROWS;
		this->bTerminal = !pReader->bBad;
		bGood = this->bTerminal;
	}
	else if(strcmp(sType, "window-change") == 0 && this->bTerminal)
	{
		this->uColumns = pReader->Number();
		this->uRows = pReader->Number();
		this->uNewSize = 1;
		bGood = true;
	}
	else if(strcmp(sType, "shell") == 0 && !this->uThread)
	{
		bGood = this->StartApplication("");
	}
	else if(strcmp(sType, "exec") == 0 && !this->uThread)
	{
		char *sCommand = pReader->TakeText();
		bGood = sCommand && this->StartApplication(sCommand);
		free(sCommand);
	}
	else if(strcmp(sType, "subsystem") == 0 && !this->uThread)
	{
		bGood = pReader->Is("sftp") && this->StartSftp();
	}
	else if(strcmp(sType, "signal") == 0 && this->uThread)
	{
		if(pReader->Is("INT") && this->uProcessId)
		{
			HostedConsole::Break(this->uProcessId);
		}
		else{
			this->Stop();
			this->SendClose();
		}
		bGood = true;
	}

	if(bAnswer)
	{
		SshMessage Answer(bGood ? SSH_CHANNEL_SUCCESS : SSH_CHANNEL_FAILURE);
		Answer.Number(this->uClientNumber);
		this->pSession->Transport.Send(&Answer);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What was typed, or for SFTP. CTRL+C goes past the keys that the application did not read yet, and throws those away.
void SshChannel::OnData(SshReader *pReader)
{
	uint uBytes;
	const byte *pData = pReader->String(&uBytes);
	{
		MutexGuard Guard(&this->KeyLock);
		if(uBytes > this->uClientWindow)
		{
			return; //More than it may send.
		}
		this->uClientWindow -= uBytes;
		if(this->pInput)
		{
			const uint uAt = (this->uFirstInput + this->uInputBytes) % CHANNEL_SFTP_WINDOW;
			const uint uPart = (uBytes < CHANNEL_SFTP_WINDOW - uAt) ? uBytes : CHANNEL_SFTP_WINDOW - uAt;
			memcpy(this->pInput + uAt, pData, uPart);
			memcpy(this->pInput, pData + uPart, uBytes - uPart); //The rest of it is at the start.
			this->uInputBytes += uBytes;
			this->InputCame.Set();
			return;
		}
		for(uint uAt = 0; uAt <= uBytes && this->bTerminal; uAt++)
		{
			KEYPRESS Key;
			if(!((uAt < uBytes) ? this->Decoder.Add(pData[uAt], &Key) : this->Decoder.End(&Key)))
			{
				continue;
			}
			if(Key.uKey == KEY_C && Key.uModifiers == KEYMOD_CTRL)
			{
				this->uKeyCount = 0;
				if(this->uProcessId)
				{
					HostedConsole::Break(this->uProcessId);
				}
				continue;
			}
			this->Keys[(this->uFirstKey + this->uKeyCount) % CHANNEL_WINDOW] = Key;
			this->uKeyCount++;
		}
	}
	this->PassKeys();
}

void SshChannel::PassKeys(void)
{
	uint uMore = 0;
	{
		MutexGuard Guard(&this->KeyLock);
		while(this->uKeyCount && this->uProcessId && HostedConsole::SendKey(this->uProcessId, &this->Keys[this->uFirstKey]))
		{
			this->uFirstKey = (this->uFirstKey + 1) % CHANNEL_WINDOW;
			this->uKeyCount--;
		}
		//What a command without a terminal gets is not used, but the client must be able to go on.
		uMore = CHANNEL_WINDOW - this->uKeyCount - this->uClientWindow;
		uMore = (uMore >= WINDOW_STEP) ? uMore : 0;
		this->uClientWindow += uMore;
	}
	if(uMore)
	{
		this->SendWindow(uMore);
	}
}

void SshChannel::SendWindow(uint uMore)
{
	SshMessage Message(SSH_CHANNEL_WINDOW);
	Message.Number(this->uClientNumber);
	Message.Number(uMore);
	this->pSession->Transport.Send(&Message);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SshChannel::StartApplication(const char *sCommand)
{
	if(*sCommand)
	{
		const uint uSize = strlen(sCommand) + 4;
		free(this->sArguments); //If the thread could not be started before.
		this->sArguments = (char *)malloc(uSize);
		if(!this->sArguments)
		{
			return false;
		}
		snprintf(this->sArguments, uSize, "/C %s", sCommand);
	}
	this->pSession->Log("%s%s%s", *sCommand ? "runs: " : this->bTerminal ? "starts a shell" : "asks for a shell without a terminal",
		sCommand, (*sCommand && this->bTerminal) ? " (on a terminal)" : "");
	return CreateThread(&SshChannel::ThreadProc, this, &this->uThread);
}

bool SshChannel::StartSftp(void)
{
	this->pSession->Log("starts sftp");
	this->pInput = (byte *)malloc(CHANNEL_SFTP_WINDOW);
	return this->pInput && CreateThread(&SshChannel::ThreadProc, this, &this->uThread);
}

int SshChannel::ThreadProc(void *pArgument)
{
	SshChannel *pChannel = (SshChannel *)pArgument;
	if(pChannel->pInput)
	{
		pChannel->RunSftp();
	}
	else if(pChannel->bTerminal)
	{
		pChannel->RunTerminal();
	}
	else{
		pChannel->RunCommand();
	}
	return 0;
}

//The shell runs the command, so that it can also be one of its own, like dir. Its text goes to the client as it is.
void SshChannel::RunCommand(void)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!this->sArguments)
	{
		this->SendError("A shell of TediOS needs a terminal: use ssh -t, or give it a command.\r\n");
		this->Finish(EXIT_NOT_STARTED);
		return;
	}
	PipedProcess Process;
	if(!FindInstalledApplication("Shell", sPath) || Process.Start(sPath, this->sArguments) != PROCESS_EXITED)
	{
		this->SendError("The shell could not be started.\r\n");
		this->Finish(EXIT_NOT_STARTED);
		return;
	}

	char *pText = (char *)malloc(READ_SIZE);
	bool bFirst = true;
	while(pText && !this->bStop)
	{
		uint uBytes = Process.Read(pText, READ_SIZE, WAIT_TIME);
		if(uBytes == PIPE_TIMEOUT)
		{
			continue;
		}
		if(uBytes == 0 || uBytes == PIPE_ERROR)
		{
			break;
		}
		//Commands start on a new line, because on a screen the prompt is before them.
		const uint uSkip = (bFirst && pText[0] == '\n') ? 1 : 0;
		bFirst = false;
		if(!this->SendData(pText + uSkip, uBytes - uSkip, false))
		{
			break;
		}
	}
	free(pText);
	int iExitCode = 0;
	const uint uResult = Process.Close(&iExitCode); //Ends it if it still runs.
	this->Finish((uResult == PROCESS_EXITED) ? (uint)iExitCode : EXIT_ENDED);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SshChannel::RunSftp(void)
{
	SftpServer *pServer = new SftpServer(this);
	pServer->Run();
	delete pServer;
	this->Finish(0);
}

//The client is told that it can send more once a quarter of the window is free: after every message would be too often.
bool SshChannel::ReadInput(void *pOut, uint uBytes)
{
	byte *pNext = (byte *)pOut;
	while(uBytes > 0 && !this->bStop)
	{
		const bool bEnded = this->bInputEnded; //Before looking, because what came before the end counts.
		uint uPart, uMore;
		{
			MutexGuard Guard(&this->KeyLock);
			const uint uStraight = CHANNEL_SFTP_WINDOW - this->uFirstInput; //Until the end of the circle.
			uPart = (uBytes < this->uInputBytes) ? uBytes : this->uInputBytes;
			uPart = (uPart < uStraight) ? uPart : uStraight;
			memcpy(pNext, this->pInput + this->uFirstInput, uPart);
			this->uFirstInput = (this->uFirstInput + uPart) % CHANNEL_SFTP_WINDOW;
			this->uInputBytes -= uPart;
			if(this->uInputBytes == 0)
			{
				this->InputCame.Reset();
			}
			uMore = CHANNEL_SFTP_WINDOW - this->uInputBytes - this->uClientWindow;
			uMore = (uMore >= CHANNEL_SFTP_WINDOW / 4) ? uMore : 0;
			this->uClientWindow += uMore;
		}
		if(uMore)
		{
			this->SendWindow(uMore);
		}
		pNext += uPart;
		uBytes -= uPart;
		if(uPart == 0)
		{
			if(bEnded)
			{
				return false;
			}
			this->InputCame.Wait(WAIT_TIME);
		}
	}
	return uBytes == 0;
}

void SshChannel::LogChange(const char *sWhat, const char *sPath)
{
	this->pSession->Log("%s %s", sWhat, sPath);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SshChannel::RunTerminal(void)
{
	char sPath[APPLICATION_MAX_PATH];
	TerminalScreen *pScreen = new TerminalScreen(this); //Too large for the stack.

	//The console is as large as the terminal, but applications expect some size, and there is a limit to all of it together.
	SYSCONSOLESTART Options;
	memset(&Options, 0, sizeof(Options));
	const uint uWidth = (this->uColumns < MIN_COLUMNS) ? MIN_COLUMNS : (this->uColumns > MAX_COLUMNS) ? MAX_COLUMNS : this->uColumns;
	const uint uHeight = (this->uRows < MIN_ROWS) ? MIN_ROWS : this->uRows;
	Options.uWidth = uWidth;
	Options.uHeight = (uHeight > CONSOLE_MAX_CELLS / uWidth) ? CONSOLE_MAX_CELLS / uWidth : uHeight;
	Options.bTextOnly = true;

	uint uId = 0;
	if(!pScreen->SetSize(this->uColumns, this->uRows) || !FindInstalledApplication("Shell", sPath)
		|| HostedConsole::Start(sPath, this->sArguments ? this->sArguments : "NOSTARTUP", &uId, &Options) != PROCESS_EXITED)
	{
		this->SendError("The shell could not be started.\r\n");
		this->Finish(EXIT_NOT_STARTED);
		delete pScreen;
		return;
	}
	this->uProcessId = uId;

	uint uExitCode = EXIT_ENDED;
	uint uDrawn = GetTickCount() - DRAW_INTERVAL;
	while(!this->bStop)
	{
		const uint uPassed = GetTickCount() - uDrawn;
		if(uPassed < DRAW_INTERVAL)
		{
			Sleep(DRAW_INTERVAL - uPassed);
		}
		if(AtomicSwap(&this->uNewSize, 0) && !pScreen->SetSize(this->uColumns, this->uRows))
		{
			break;
		}
		SYSCONSOLEINFO Info;
		bool bAgain;
		if(!HostedConsole::GetInfo(uId, &Info) || !pScreen->Update(uId, &Info, &bAgain))
		{
			break; //It was killed, or the client is gone.
		}
		uDrawn = GetTickCount();
		if(Info.uResult != PROCESS_RUNNING && !bAgain)
		{
			uExitCode = (Info.uResult == PROCESS_EXITED) ? (uint)Info.iExitCode : EXIT_ENDED;
			break;
		}
		this->PassKeys();
		if(!bAgain)
		{
			HostedConsole::WaitForChange(uId, this->uKeyCount ? KEY_WAIT : WAIT_TIME);
		}
	}

	{
		MutexGuard Guard(&this->KeyLock); //Nobody uses the id after it.
		this->uProcessId = 0;
	}
	KillProcess(uId); //Also frees the console of one that ended.
	pScreen->End();
	this->Finish(uExitCode);
	delete pScreen;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
