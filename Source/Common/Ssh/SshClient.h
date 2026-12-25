////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SSHCLIENT_H_
#define _SSH_SSHCLIENT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The client of SSH 2: a connection to a server, logging in, and one channel, which is a terminal, a command, or a subsystem like SFTP.

    In this order: Connect(), compare ServerKey() with the one that this server had before, StartLogin() and the Try functions until one of them is true,
        OpenChannel(), and AskTerminal(), Run() or StartSubsystem(). SshLogin.h does all until the channel, with its questions to the user.

    One thread calls Process(), and gets the data of the server in an SshReceiver. Send() can be called by another one at the same time: it waits when
        the server can not take more. In the thread of Process() it processes what comes while it waits.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SshTransport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SSH_DEFAULT_PORT		22
#define SSH_NO_EXIT_CODE		(-1)

#define SSH_LOGIN_FAILED		0		//Try something else, if there is anything.
#define SSH_LOGIN_DONE			1
#define SSH_LOGIN_ENDED			2		//The connection is gone, see Error().

//What the server sends for the channel.
class SshReceiver {
public:
	virtual ~SshReceiver(void) {}
	virtual void OnData(const byte *pData, uint uBytes, bool bErrors) = 0;	//bErrors: what a command wrote as an error.
};

//Who logs in.
class SshUser {
public:
	virtual ~SshUser(void) {}
	virtual void OnText(const char *sText) = 0;		//The server says something, like who may use it. One or more lines.
	virtual bool OnQuestion(const char *sQuestion, bool bShow, char *sAnswer, uint uMaxSize) = 0;	//False to give up. bShow: the answer is no secret.
};

class SshClient {
public:
	SshClient(void);
	~SshClient(void);

	bool Connect(const char *sHost, uint uPort);	//False: see Error().
	const byte *ServerKey(void) const { return this->Transport.ServerKey(); }
	const char *ServerVersion(void) const { return this->Transport.PeerVersion(); }

	//Logging in. These return SSH_LOGIN_*.
	uint StartLogin(const char *sUserName, SshUser *pUser);	//Done, if the server wants to know nothing.
	bool CanUse(const char *sMethod) const;					//"publickey", "password" or "keyboard-interactive": does the server take that now?
	uint TryKey(const byte *pSecretKey);
	uint TryPassword(const char *sPassword);
	uint TryQuestions(void);								//The server asks them, often one for the password.

	//The channel.
	bool OpenChannel(SshReceiver *pReceiver, uint uWindow);	//uWindow: the bytes that the server can send before it has to wait.
	bool AskTerminal(const char *sType, uint uColumns, uint uRows);
	bool Run(const char *sCommand);							//"" is the shell of the user.
	bool StartSubsystem(const char *sName);
	uint Process(uint uTimeout);							//SSH_RECEIVED after one message, SSH_TIMEOUT, or SSH_CLOSED when the channel or the connection ended.
	bool Send(const void *pData, uint uBytes);
	bool SendEnd(void);										//There is no more input.

	void Disconnect(void);									//As it should end. For the thread of Process().
	void Close(void) { this->bEnded = true; this->WindowOpen.Set(); this->Transport.Close(); }	//At once. Any thread.

	bool HasEnded(void) const { return this->bChannelClosed || this->bEnded; }
	bool WasClosed(void) const { return this->bChannelClosed; }	//By the server, as it should end.
	int ExitCode(void) const { return this->iExitCode; }	//Of the command, or SSH_NO_EXIT_CODE.
	const char *Signal(void) const { return this->sSignal; }	//What terminated the command, like "KILL", or "".
	const char *Error(void);								//A sentence without its dot. Never empty.

private:
	SshClient(const SshClient &);
	SshClient &operator=(const SshClient &);

	uint ReadAnswer(SshReader *pOut);			//The next message of the login. SSH_*.
	uint FinishLogin(void);						//Waits for the result of one try.
	void StartRequest(SshWriter *pOut, const char *sMethod);
	void Handle(SshReader *pMessage);
	void OnRequest(SshReader *pMessage);
	void TakeData(SshReader *pMessage, bool bErrors);
	bool AskChannel(const SshWriter *pRequest);	//Sends it, and waits for the answer.
	bool Fail(const char *sFormat, ...) __attribute__((format(printf, 2, 3)));	//Always false.

	SshTransport Transport;
	SshUser *pUser;
	SshReceiver *pReceiver;
	char sUserName[128];
	char sMethods[256];				//Those that the server still takes, with commas.
	char sError[512];
	char sSignal[32];

	uint uThread;					//The one of Process().
	uint uLastHeard;
	uint uAlive;					//How often the server was asked if it is still there, since it said something.

	Mutex Lock;						//For the window.
	Event WindowOpen;
	uint uWindow;					//What can be sent now.
	uint uMaxData;					//Of one message.
	uint uServerNumber;				//Of the channel.
	uint uOurWindow;
	uint uTaken;					//What came since the server was told that it can send more.

	volatile bool bEnded;			//The connection.
	volatile bool bChannelOpen;
	volatile bool bChannelClosed;
	uint uAnswer;					//ANSWER_*, to the last request for the channel.
	int iExitCode;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
