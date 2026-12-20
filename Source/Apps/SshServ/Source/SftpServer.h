////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SFTPSERVER_H_
#define _SSHSERV_SFTPSERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SFTP: the files of TediOS for scp, sftp, WinSCP and others, on a channel of SSH. This is version 3 of the protocol, which is
        what all of them use (draft-ietf-secsh-filexfer-02), with the extensions of OpenSSH that are useful here.

    Paths look like "/C:/Apps/EDIT.BXE": the root has the disks as its directories. "C:/Apps" and "C:\Apps" are good too, and one
        that does not start with a disk is on SFTP_START.

    Every request has a number, and gets one answer with that number. A client sends many without waiting for the answers, which
        is what makes it fast. They are handled one after the other.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "SshPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SFTP_MAX_DATA		65536					//Of one read or write. A client that asks to read more gets this.
#define SFTP_MAX_MESSAGE	(SFTP_MAX_DATA + 1024)
#define SFTP_START			"/C:"

//Where the messages come from and go to.
class SftpStream {
public:
	virtual ~SftpStream(void) {}
	virtual bool ReadInput(void *pOut, uint uBytes) = 0;	//Waits for all of it. False if the client is done, or gone.
	virtual bool SendOutput(const char *pData, uint uBytes) = 0;
	virtual bool IsGone(void) = 0;							//The client. What takes long stops then.
	virtual void LogChange(const char *sWhat, const char *sPath) = 0;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SftpServer {
public:
	SftpServer(SftpStream *pStream);
	~SftpServer(void);

	void Run(void);			//Until the client is done.

private:
	typedef struct _tag_Open {
		bool bUsed;
		uint uNumber;		//Also in the handle that the client has, so that an old one is not another file.
		File *pFile;		//NULL for a directory.
		bool bWrite;
		bool bAppend;		//Everything is written at the end.
		uint uPosition;		//Of the file, or for ReadDirectory().
		uint uSize;
		bool bSetTime;		//When it is closed, because an open file can not get one.
		SYSFILETIME Modified;
		char sPath[APPLICATION_MAX_PATH];	//"" for the root.
	} OPEN;

	void Handle(byte uType);				//One request.
	void OnInit(void);
	void OnOpen(void);
	void OnClose(void);
	void OnRead(void);
	void OnWrite(void);
	void OnStat(bool bHandle);				//bHandle: of an open file, and not of a path.
	void OnSetStat(bool bHandle);
	void OnOpenDirectory(void);
	void OnReadDirectory(void);
	void OnRemove(bool bDirectory);
	void OnMakeDirectory(void);
	void OnRealPath(void);
	void OnRename(bool bReplace);
	void OnExtended(void);
	void OnLimits(void);
	void OnFreeSpace(void);
	void OnCopyData(void);

	bool GetPath(char *sOut);				//The next path, like "C:\Apps". "" is the root. If it is bad, that is the answer.
	OPEN *GetHandle(bool bFile);			//The same for a handle, NULL if it is bad.
	OPEN *FindWritten(const char *sPath);	//The file that this client has open for writing, NULL if it has not.
	OPEN *NewHandle(const char *sPath);		//NULL if there is no memory, which is the answer then.
	void FreeHandle(OPEN *pOpen);
	bool WriteAt(OPEN *pOpen, uint uPosition, const void *pData, uint uBytes);
	bool SetSize(OPEN *pOpen, uint uSize);	//Larger or smaller.
	static bool OnProgress(FILEOPERATION *pOperation);

	void Begin(byte uType);					//An answer to this request.
	void Send(void);
	void SendStatus(uint uStatus, const char *sText);
	void SendResult(bool bGood);			//Of a function of FileSystem or File.
	void SendError(uint uError);			//SFSERROR_*
	void SendHandle(const OPEN *pOpen);
	void PutAttributes(const SYSFILEINFO *pInfo);
	void PutLong(ui64 uValue);
	uint GetLong(void);						//At most 0xFFFFFFFF, because files can not be larger.

	uint ToUnix(const SYSFILETIME *pTime);	//Files have local times, and SFTP has UTC.
	void FromUnix(uint uTime, SYSFILETIME *pOut);

	SftpStream *pStream;
	Preferences Prefs;						//For the time zone.
	byte *pIn;
	byte *pOut;
	SshReader Reader;
	SshWriter Writer;
	uint uId;								//Of the request.
	uint uNextNumber;
	bool bGood;								//False when the client is gone.
	OPEN *pOpen;							//The open files and directories. It grows.
	uint uOpenCount;						//Entries, also those that are not in use.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
