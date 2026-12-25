////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SFTPCLIENT_H_
#define _SSH_SFTPCLIENT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The files of another system, over the subsystem "sftp" of an SshClient that is logged in. See SftpProtocol.h.

    Download() and Upload() do not wait for the answer to each part of a file: many requests are on their way at the same time, so that a slow way to
        the server does not make it slow.

    Paths are those of the server, with slashes. One that does not start with a slash is in the directory where the server starts, which on most is that
        of the user.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SftpProtocol.h"
#include "SshClient.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SFTP_PATH_SIZE			4096
#define SFTP_HANDLE_SIZE		256		//The protocol allows no longer ones.
#define SFTP_REQUESTS			64		//On their way at the same time.

typedef struct _tag_Sftp_Info {
	bool bSize;				//Is it known?
	ui64 uSize;
	uint uMode;				//SFTP_MODE_* and the permissions, 0 if it is not known.
	uint uModified;			//Seconds since 1970 in UTC, 0 if it is not known.
} SFTPINFO;

inline bool IsSftpDirectory(const SFTPINFO *pInfo) { return (pInfo->uMode & SFTP_MODE_KIND) == SFTP_MODE_DIRECTORY; }

typedef struct _tag_Sftp_Handle {
	byte Data[SFTP_HANDLE_SIZE];
	uint uBytes;
} SFTPHANDLE;

//Called while a file is copied, with the bytes that are done. False to stop.
typedef bool (*SFTPPROGRESS)(void *pUserData, ui64 uDone);

//One name of a directory. False to stop.
typedef bool (*SFTPENTRY)(void *pUserData, const char *sName, const SFTPINFO *pInfo);

class SftpClient : public SshReceiver {
public:
	SftpClient(void);
	~SftpClient(void);

	bool Start(SshClient *pClient);		//Opens the channel of it.

	//These return false when it failed, see Error(). HasEnded() of the SshClient tells if anything else can work.
	bool GetRealPath(const char *sPath, char *sOut);				//A complete one. Room for SFTP_PATH_SIZE.
	bool GetInfo(const char *sPath, SFTPINFO *pOut, bool bLink = false);	//bLink: of a link, and not of what it leads to.
	bool ListDirectory(const char *sPath, SFTPENTRY pOnEntry, void *pUserData);	//Without "." and "..".
	bool MakeDirectory(const char *sPath);
	bool SetTime(const char *sPath, uint uModified);

	bool Download(const char *sFrom, File *pTo, SFTPPROGRESS pProgress, void *pUserData);
	bool Upload(File *pFrom, const char *sTo, SFTPPROGRESS pProgress, void *pUserData);

	bool NotFound(void) const { return this->uStatus == SFTP_STATUS_NO_FILE; }	//Why the last one failed.
	const char *Error(void);		//A sentence without its dot.

	virtual void OnData(const byte *pData, uint uBytes, bool bErrors);

private:
	struct REQUEST {
		uint uId;
		ui64 uPosition;
		uint uBytes;		//That were asked for, or that came.
		byte *pData;		//What came before it was its turn.
		bool bAnswered;
		bool bEnd;			//There was nothing any more.
	};

	SftpClient(const SftpClient &);
	SftpClient &operator=(const SftpClient &);

	void Begin(byte uType);						//Of a request, with a new number.
	bool Send(void);
	bool ReadAnswer(uint *pId, byte *pType);	//The next one. Reader is after its number.
	bool Ask(byte *pType);						//Sends the request, and waits for its answer.
	bool AskStatus(void);						//The same for those that only work or not.
	bool AskHandle(SFTPHANDLE *pOut);
	bool TakeStatus(void);						//True if it says that all is well.
	void TakeInfo(SFTPINFO *pOut);
	bool Open(const char *sPath, uint uHow, SFTPHANDLE *pOut);
	bool CloseHandle(const SFTPHANDLE *pHandle);
	bool Fail(const char *sWhy);				//Always false.
	bool AskPart(const SFTPHANDLE *pHandle, REQUEST *pRequest);

	SshClient *pClient;
	SshReader Reader;
	byte *pOut;					//The request.
	SshWriter Writer;
	uint uNextId;
	uint uStatus;				//SFTP_STATUS_* of the last failure.
	char sError[512];

	byte *pIn;					//What came and is not processed yet.
	uint uInSize;
	uint uInUsed;
	uint uInDone;				//Of those, the bytes before the next answer.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
