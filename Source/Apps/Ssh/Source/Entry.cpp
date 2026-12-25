////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_ENTRY_CPP_
#define _SSH_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A terminal or a command of another system, over SSH 2: "ssh [user@]host [command]". See SshLogin.h for what it keeps, and Terminal.h for the terminal.

    The first thread receives from the server and writes to the screen. A second one sends the keys, or the input that comes from another application.
        It is not waited for: when the first one is done, the process ends.

    With a terminal, CTRL+C is a key for the other system. To leave a server that does not answer any more, there is ~. at the start of a line.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/Ssh/SshLogin.h"
#include "../../../Common/Ssh/TerminalKeys.h"
#include "Terminal.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define EXIT_FAILED			255		//Of ssh itself. All others are those of the command.
#define SCREEN_WINDOW		65536	//CTRL+C stops a long text after at most so many bytes.
#define KEY_INTERVAL		5
#define ALIVE_TIME			10000	//How often it looks if the server is still there.
#define INPUT_SIZE			16384

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SshSession : public SshReceiver, public TerminalAnswers {
public:
	SshSession(void) { this->bScreen = false; this->bLeft = false; }

	int Run(SSHTARGET *pTarget, const char *sCommand, bool bWantsTerminal);

	virtual void OnData(const byte *pData, uint uBytes, bool bErrors);
	virtual void OnAnswer(const char *sText, uint uLength);

private:
	static int KeyThread(void *pSession);
	static int InputThread(void *pSession);
	void SendKeys(void);

	SshClient Client;
	Terminal Display;
	bool bScreen;				//The text goes to the screen, not to a file or another application.
	volatile bool bLeft;		//With ~.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//To a pipe it goes as it is, also zeros.
static void WriteBytes(const byte *pData, uint uBytes)
{
	char sPart[1025];
	while(uBytes > 0)
	{
		uint uPart = 0;
		while(uPart < sizeof(sPart) - 1 && uPart < uBytes && pData[uPart])
		{
			sPart[uPart] = (char)pData[uPart];
			uPart++;
		}
		sPart[uPart] = '\0';
		if(uPart)
		{
			Console::PutS(sPart);
		}
		else{
			Console::PutCh(0);
			uPart = 1;
		}
		pData += uPart;
		uBytes -= uPart;
	}
}

void SshSession::OnData(const byte *pData, uint uBytes, bool)
{
	if(this->bScreen)
	{
		this->Display.Write(pData, uBytes);
		this->Display.Flush();
	}
	else{
		WriteBytes(pData, uBytes);
	}
}

void SshSession::OnAnswer(const char *sText, uint uLength)
{
	this->Client.Send(sText, uLength);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int SshSession::InputThread(void *pSession)
{
	SshSession *pThis = (SshSession *)pSession;
	byte *pInput = (byte *)malloc(INPUT_SIZE);
	uint uBytes;
	while(pInput && (uBytes = GetPipeInput(pInput, INPUT_SIZE)) > 0 && pThis->Client.Send(pInput, uBytes));
	pThis->Client.SendEnd();
	free(pInput);
	return 0;
}

int SshSession::KeyThread(void *pSession)
{
	((SshSession *)pSession)->SendKeys();
	return 0;
}

//Several keys that are there already go together: text that was pasted.
void SshSession::SendKeys(void)
{
	bool bLineStart = true;
	bool bTilde = false;	//It was typed at the start of a line, and not sent yet.
	while(!this->Client.HasEnded())
	{
		char sText[512];
		uint uLength = 0;
		KEYPRESS Key;
		while(uLength + KEYS_SEQUENCE + 1 < sizeof(sText) && Keyboard::TryGetKey(&Key))
		{
			if(bTilde && Key.cCharacter == '.')
			{
				this->bLeft = true;
				this->Client.Close(); //The other thread sees that.
				return;
			}
			if(bLineStart && !bTilde && Key.cCharacter == '~')
			{
				bTilde = true;
				continue;
			}
			if(bTilde && Key.cCharacter != '~') //~~ is one of them.
			{
				sText[uLength++] = '~';
			}
			bTilde = false;
			uLength += KeyToTerminal(&Key, this->Display.ApplicationKeys(), sText + uLength);
			bLineStart = Key.uKey == KEY_RETURN || Key.cCharacter == '\r' || (Key.uKey == KEY_C && (Key.uModifiers & KEYMOD_CTRL));
		}
		if(uLength)
		{
			this->Client.Send(sText, uLength);
		}
		else{
			Sleep(KEY_INTERVAL);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int SshSession::Run(SSHTARGET *pTarget, const char *sCommand, bool bWantsTerminal)
{
	uint uThread;
	const bool bPiped = HasPipeInput();
	const bool bTerminal = (bWantsTerminal || !*sCommand) && !bPiped && !IsOutputPiped();
	this->bScreen = !IsOutputPiped();
	if(!SshLogin::Open(&this->Client, pTarget))
	{
		return EXIT_FAILED;
	}
	if((this->bScreen && !this->Display.Start(this, !bTerminal)) || !this->Client.OpenChannel(this, SCREEN_WINDOW)
		|| (bTerminal && !this->Client.AskTerminal(TERMINAL_TYPE, this->Display.Columns(), this->Display.Rows())) || !this->Client.Run(sCommand))
	{
		printf("%s.\n", this->Client.Error());
		this->Client.Disconnect();
		return EXIT_FAILED;
	}
	if(bTerminal)
	{
		Keyboard::SetBreakAsKey(true);
	}
	if(!bTerminal && !bPiped)
	{
		this->Client.SendEnd(); //The keyboard is not its input without a terminal.
	}
	else if(!CreateThread(bTerminal ? KeyThread : InputThread, this, &uThread))
	{
		printf("There is not enough memory.\n");
		this->Client.Disconnect();
		return EXIT_FAILED;
	}

	while(this->Client.Process(ALIVE_TIME) != SSH_CLOSED); //The size of a console never changes.

	const bool bGood = this->Client.WasClosed();
	Keyboard::SetBreakAsKey(false);
	if(this->bScreen)
	{
		this->Display.End();
	}
	if(!bGood)
	{
		printf("%s.\n", this->bLeft ? "You left" : this->Client.Error());
		return EXIT_FAILED;
	}
	if(*this->Client.Signal())
	{
		printf("The command was terminated: %s.\n", this->Client.Signal());
	}
	const int iExitCode = this->Client.ExitCode();
	this->Client.Disconnect();
	return (iExitCode == SSH_NO_EXIT_CODE) ? EXIT_FAILED : iExitCode;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The words of the command with a space between them, without the quotes that kept them together here: "a > b" is for the shell there. For free(), NULL
//	without memory.
static char *JoinCommand(const char *sArguments)
{
	const uint uSize = strlen(sArguments) + 1; //It never gets longer.
	char *sCommand = (char *)malloc(uSize);
	uint uLength = 0;
	char *sWord;
	while(sCommand && (sWord = TakeArgument(&sArguments)) != NULL)
	{
		uLength += snprintf(sCommand + uLength, uSize - uLength, "%s%s", uLength ? " " : "", sWord);
		free(sWord);
	}
	if(sCommand)
	{
		sCommand[uLength] = '\0';
	}
	return sCommand;
}

static int ShowUsage(void)
{
	printf("Usage: ssh [-p port] [-t] [user@]host [command]\n"
		"       ssh -k                  your key: a server lets you in without a password\n"
		"                               when this line is in its file authorized_keys\n"
		"       ssh [-p port] -R host   forgets the key of a server\n\n"
		"  -p port   if it is not 22\n"
		"  -t        a terminal for the command too, for one that asks something or uses the\n"
		"            whole screen\n\n"
		"CTRL+C goes to the other system. To leave one that does not answer any more, type\n"
		"~. at the start of a line.\n");
	return EXIT_FAILED;
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[SSH_MAX_HOST + 130];
	SSHTARGET Target;
	bool bTerminal = false;
	bool bForget = false;
	memset(&Target, 0, sizeof(Target));
	Target.uPort = SSH_DEFAULT_PORT;
	Keyboard::KillCommand(false);
	SshLogin::StartLine();
	for(;;)
	{
		if(!NextArgument(&sArguments, sWord, sizeof(sWord)))
		{
			return ShowUsage();
		}
		if(sWord[0] != '-')
		{
			break;
		}
		if(strcmp(sWord, "-k") == 0)
		{
			return SshLogin::ShowKey() ? 0 : EXIT_FAILED;
		}
		else if(strcmp(sWord, "-t") == 0)
		{
			bTerminal = true;
		}
		else if(strcmp(sWord, "-R") == 0)
		{
			bForget = true;
		}
		else if(strcmp(sWord, "-p") == 0 && NextArgument(&sArguments, sWord, sizeof(sWord)) && IsNumeric(sWord) && atoi(sWord) > 0
			&& atoi(sWord) < 65536)
		{
			Target.uPort = atoi(sWord);
		}
		else{
			return ShowUsage();
		}
	}
	if(!SshLogin::ParseTarget(sWord, &Target))
	{
		return ShowUsage();
	}
	if(bForget)
	{
		return SshLogin::Forget(&Target) ? 0 : EXIT_FAILED;
	}
	char *sCommand = JoinCommand(sArguments);
	if(!sCommand)
	{
		printf("There is not enough memory.\n");
		return EXIT_FAILED;
	}
	SshSession *pSession = new SshSession(); //It is large for a stack.
	if(!pSession)
	{
		printf("There is not enough memory.\n");
		return EXIT_FAILED;
	}
	const int iExitCode = pSession->Run(&Target, sCommand, bTerminal);
	Exit(iExitCode); //The other thread still uses the session.
	return iExitCode;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
