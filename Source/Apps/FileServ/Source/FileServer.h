////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILESERV_FILESERVER_H_
#define _FILESERV_FILESERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The server and a session for each client. FileSession.cpp answers the messages of Protocol.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Program/API.h"
#include "../../../Common/Packets/Packets.h"
#include "Protocol.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class FileServer;

typedef struct _tag_Open_File {
	File *pFile;			//NULL when the slot is free.
	bool bWrite;
	bool bReplace;
	char sTarget[FILESERV_PATH_SIZE];	//What a written file becomes.
	char sTemp[FILESERV_PATH_SIZE];		//Where it is written until then.
} OPENFILE;

class FileSession : public PacketSession {
public:
	FileSession(FileServer *pOwner);
	virtual ~FileSession(void);

protected:
	virtual bool OnOpen(void);
	virtual bool OnPacket(Packet *pIn);
	virtual void OnClose(void);
	virtual uint IdleTime(void) { return FILESERV_IDLE_TIME; }

private:
	//Answers. They return false when the answer could not be sent: then the session ends.
	bool Send(Packet *pIn, Packet *pOut);
	bool Ok(Packet *pIn);
	bool Error(Packet *pIn, uint uCode, const char *sText);
	bool FileError(Packet *pIn, const char *sWhat, const char *sPath);	//With the last error of the file system.
	bool GetPath(Packet *pIn, char *sOut);	//A complete path, like "C:\Folder". False if it is not.
	void Log(const char *sText);
	void PutEntry(Packet *pOut, const SYSFILEINFO *pInfo);

	bool OnHello(Packet *pIn);
	bool OnLogin(Packet *pIn);
	bool OnDisks(Packet *pIn);
	bool OnList(Packet *pIn);
	bool OnInfo(Packet *pIn);
	bool OnCreateFolder(Packet *pIn);
	bool OnDelete(Packet *pIn);
	bool OnMove(Packet *pIn);
	bool OnCopy(Packet *pIn);
	bool OnOpenRead(Packet *pIn);
	bool OnRead(Packet *pIn);
	bool OnOpenWrite(Packet *pIn);
	bool OnWrite(Packet *pIn);
	bool OnClose(Packet *pIn);
	bool OnHash(Packet *pIn);
	bool OnSystem(Packet *pIn);

	OPENFILE *GetFile(Packet *pIn);			//From the handle in the packet, NULL if there is no such file.
	void CloseFile(OPENFILE *pOpen, bool bKeep);
	bool DeleteTree(const char *sPath);
	bool CopyTree(const char *sFrom, const char *sTo);
	bool CopyFile(const char *sFrom, const char *sTo);
	char **ReadNames(const char *sFolder, uint *uCount);	//NULL if it failed. Free with FreeNames().
	static void FreeNames(char **sNames, uint uCount);

	FileServer *pOwner;
	bool bHello;
	bool bLoggedIn;
	byte Challenge[PACKET_CHALLENGE_SIZE];
	char sClient[64];
	char sAddress[IP_TEXT_SIZE];
	byte *pBuffer;			//FILESERV_MAX_READ bytes, to read and copy: too large for the stack.
	OPENFILE Files[FILESERV_MAX_FILES];
};

class FileServer : public PacketServer {
public:
	FileServer(void);
	void SetPassword(const char *sPassword);
	const char *Password(void) { return this->sPassword; }
	Mutex PrintLock;		//The sessions print from their own threads.

protected:
	virtual PacketSession *NewSession(void) { return new FileSession(this); }
	virtual void OnRefused(PacketConnection *pClient);

private:
	char sPassword[FILESERV_PASSWORD_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
