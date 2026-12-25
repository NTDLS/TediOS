////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHCHANNEL_H_
#define _SSHSERV_SSHCHANNEL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A channel: one application for the client, of which a connection can have several. "ssh tedios" makes one with the shell on a
        terminal, and "ssh tedios dir" one that runs a command and gets its text.

    Two threads use it. That of the session passes on what the client sends, and the one of the channel waits for the process. Each
        side can only send as many bytes as the other one allowed, which is the window: so a client that does not read stops
        its own application, and not the others of the same connection.

    For scp and sftp a channel has no application, but a SftpServer.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "SftpServer.h"
#include "../../../Common/Ssh/SshTransport.h"
#include "../../../Common/Ssh/TerminalKeys.h"
#include "TerminalScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHANNEL_WINDOW		4096	//Bytes that the client can send, and the keys that fit in Keys: a byte is at most one key.
#define CHANNEL_SFTP_WINDOW	262144	//The same with SFTP, as bytes.

class SshSession;

class SshChannel : public TerminalOutput, public SftpStream {
public:
	SshChannel(SshSession *pSession, uint uNumber, uint uClientNumber, uint uWindow, uint uMaxData);
	~SshChannel(void);		//Terminates the process, and waits for the thread.

	//What the client sent, after the number of the channel. From the thread of the session.
	void OnRequest(SshReader *pReader);
	void OnData(SshReader *pReader);
	void OnWindow(uint uBytes);
	void OnEnd(void);		//It sends nothing more, but still listens.
	void OnClose(void);
	void Stop(void);		//The connection is gone.

	uint Number(void) { return this->uNumber; }
	bool IsClosed(void) { return this->bClosed; }	//By both sides: it can be deleted.

	//For what is on the channel:
	virtual bool SendOutput(const char *pText, uint uBytes) { return this->SendData(pText, uBytes, false); }
	virtual bool ReadInput(void *pOut, uint uBytes);
	virtual bool IsGone(void) { return this->bStop; }
	virtual void LogChange(const char *sWhat, const char *sPath);

private:
	static int ThreadProc(void *pArgument);
	bool StartApplication(const char *sCommand);	//"" for a shell.
	bool StartSftp(void);
	void RunCommand(void);							//The thread of the channel, one of these three.
	void RunTerminal(void);
	void RunSftp(void);
	void PassKeys(void);							//To the application, as many as it takes.
	void SendWindow(uint uMore);					//Tells the client that it can send more.
	bool SendData(const void *pData, uint uBytes, bool bError);
	bool SendError(const char *sText) { return this->SendData(sText, strlen(sText), true); }
	void Finish(uint uExitCode);					//Tells the client that the process exited, and closes this side.
	void SendClose(void);

	SshSession *pSession;
	uint uNumber;
	uint uClientNumber;			//The client has its own for it.
	uint uMaxData;				//Of one message.
	bool bClosed;

	Mutex Lock;					//For the next two.
	uint uWindow;				//That the client allows.
	bool bCloseSent;
	Event WindowOpen;
	volatile bool bStop;

	uint uThread;				//0 before the application started.
	char *sArguments;			//For the shell, with the command. NULL if there is none.
	bool bTerminal;				//The client asked for one.
	volatile uint uProcessId;	//On the terminal, 0 if there is none.

	//The size of the terminal of the client. The thread takes a new one over.
	volatile uint uColumns;
	volatile uint uRows;
	volatile uint uNewSize;

	Mutex KeyLock;				//For the rest.
	TerminalKeys Decoder;
	KEYPRESS Keys[CHANNEL_WINDOW]; //That the application did not take yet, in a circle.
	uint uFirstKey;
	uint uKeyCount;
	uint uClientWindow;			//Bytes that the client can still send.
	byte *pInput;				//For SFTP, else NULL: what was not read yet, in a circle of CHANNEL_SFTP_WINDOW bytes.
	uint uFirstInput;
	uint uInputBytes;
	Event InputCame;
	volatile bool bInputEnded;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
