////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPFILESOUT_H_
#define _RDPSERV_RDPFILESOUT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Files that somebody has copied in TediOS, for pasting them at the client.

    The client asks for the list of the files, and then for parts of each one, by their number in that list. A thread of its own finds and reads them: they
        can be on a slow disk, and even on a drive of the same client, whose answers the session has to take meanwhile.

    A client can go on with a list after something else was copied. It says so with a lock, which has a number.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "RdpChannel.h"
#include "RdpNames.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILEOUT_REQUESTS	64
#define FILEOUT_LISTS		6			//That one client can keep.

class RdpFilesOut {
public:
	RdpFilesOut(RdpChannel *pNewChannel);
	~RdpFilesOut(void);

	bool Start(const RDPTIMEZONE *pNewZone);
	void Stop(void);

	//For the session:
	bool Offer(char **sPaths, uint uCount);		//What the clipboard has now. This frees the paths, with one free(). NULL for no files.
	void AskList(void);							//The client pastes, and wants the list.
	void AskFile(RdpReader *pIn);
	void Lock(uint uNumber);
	void Unlock(uint uNumber);
	void Update(void);							//Gives the answers that are ready to the channel.
	bool IsBusy(void);
	const char *TakeProblem(void);

private:
	RdpFilesOut(const RdpFilesOut &);
	RdpFilesOut &operator=(const RdpFilesOut &);

	typedef struct _tag_Out_Entry {
		char *sPath;
		uint uName;				//Where the path for the client starts.
		SYSFILEINFO Info;
	} OUTENTRY;

	typedef struct _tag_File_List {
		bool bUsed;
		uint uUsers;			//Requests that wait.
		bool bCurrent;			//The clipboard still has it.
		bool bLocked;
		uint uLock;
		char **sPaths;
		uint uPaths;
		bool bRead;				//The entries are there. Only the thread changes this and them.
		OUTENTRY *pEntries;
		uint uEntries;
		uint uRoom;
	} FILELIST;

	typedef struct _tag_File_Request {
		FILELIST *pList;
		bool bWantsList;
		uint uStream;			//The number of the client for it.
		uint uEntry;
		bool bWantsSize;
		ui64 uPosition;
		uint uBytes;
	} FILEREQUEST;

	typedef struct _tag_File_Answer {
		struct _tag_File_Answer *pNext;
		byte *pData;
		uint uBytes;
	} FILEANSWER;

	static int ThreadProc(void *pArgument);
	void Work(void);
	void AddRequest(const FILEREQUEST *pRequest);
	void AddAnswer(byte *pMessage, uint uBytes);
	void Refuse(const FILEREQUEST *pRequest);
	void Release(FILELIST *pList);				//Frees it if nobody can use it any more. The lock is held.

	void AnswerList(const FILEREQUEST *pRequest);
	void AnswerFile(const FILEREQUEST *pRequest);
	bool ReadList(FILELIST *pList);
	bool AddEntry(FILELIST *pList, const char *sPath, uint uName, const SYSFILEINFO *pInfo);
	bool AddDirectory(FILELIST *pList, uint uEntry);

	RdpChannel *pChannel;
	const RDPTIMEZONE *pZone;
	uint uThread;
	Mutex ListLock;				//For all that follows, but not while a file is read.
	Event Wake;
	volatile bool bStop;
	FILELIST Lists[FILEOUT_LISTS];
	FILEREQUEST Requests[FILEOUT_REQUESTS];
	uint uRequests;
	FILEANSWER *pFirstAnswer;
	FILEANSWER *pLastAnswer;
	uint uAnswerBytes;
	bool bWorking;
	const char *sProblem;

	File Open;					//The one of the last request: a client reads a file in many parts. For the thread only.
	const FILELIST *pOpenList;
	uint uOpenEntry;
	ui64 uOpenAt;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
