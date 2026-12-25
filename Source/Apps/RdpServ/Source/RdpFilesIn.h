////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPFILESIN_H_
#define _RDPSERV_RDPFILESIN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Files that somebody has copied at the client, for pasting them here.

    The client says which files there are, with their sizes: "Packed File List" of the document MS-RDPECLIP. They become a hidden drive that can only be
        read, and the clipboard of TediOS gets the paths there. So every application can paste them like files of any disk. The client sends what is in
        a file when somebody reads it, not before.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "RdpChannel.h"
#include "RdpNames.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILE_ENTRY			592			//Bytes of one file in the list of the client, "CLIPRDR_FILEDESCRIPTOR".
#define FILE_ENTRY_NAME		520			//Bytes of its name, at the end.
#define FILEIN_JOBS			32			//At once.
#define NO_LOCK				0

class RdpFilesIn {
public:
	//The slot is 0 or 1, for the numbers of the requests. The client keeps the files for the lock until it hears otherwise.
	RdpFilesIn(RdpChannel *pNewChannel, uint uNewSlot, uint uNewLock);
	~RdpFilesIn(void);

	//pList is what the client sent. sError gets what is wrong.
	bool Create(const byte *pList, uint uBytes, const RDPTIMEZONE *pZone, const char **sError);
	bool ToClipboard(uint *pChange);
	uint Lock(void) const { return this->uLock; }
	uint Slot(void) const { return this->uSlot; }

	void Update(byte *pBuffer);									//Takes what applications want. The buffer has DRIVE_MAX_DATA bytes.
	void Complete(uint uNumber, bool bGood, RdpReader *pIn);	//An answer of the client.
	bool IsBusy(void) const { return this->uJobs > 0; }

private:
	RdpFilesIn(const RdpFilesIn &);
	RdpFilesIn &operator=(const RdpFilesIn &);

	typedef struct _tag_Client_Entry {
		char *sPath;			//Like "\Pictures\Cat.jpg".
		uint uName;				//Where the name starts.
		uint uIndex;			//In the list of the client, NOT_LISTED for a directory that is only in the paths of others.
		bool bHasSize;
		SYSFILEINFO Info;
	} CLIENTENTRY;

	typedef struct _tag_File_In_Job {
		bool bUsed;
		uint uGeneration;
		DRIVEREQUEST Request;
		uint uEntry;
		uint uWaiting;
		uint uSince;
		bool bFailed;
		bool bAnswered;
		byte *pData;
		uint uPartBytes[4];
	} JOB;

	bool AddEntry(RdpReader *pIn, uint uIndex, const RDPTIMEZONE *pZone);
	bool AddPath(const char *sPath, uint uIndex, const SYSFILEINFO *pInfo, bool bHasSize);
	void Sort(void);
	void Sift(uint uAt, uint uCount);
	static int Compare(const CLIENTENTRY *pLeft, const CLIENTENTRY *pRight);
	CLIENTENTRY *Find(const char *sPath) const;

	JOB *NewJob(void);
	void Start(JOB *pJob);
	void ListDirectory(JOB *pJob);
	bool Ask(JOB *pJob, uint uPart, uint uFlags, ui64 uPosition, uint uBytes);
	void Finish(JOB *pJob);
	void AnswerInfo(JOB *pJob);
	void Fail(JOB *pJob, uint uError);

	RdpChannel *pChannel;
	uint uSlot;
	uint uLock;
	DriveServer Server;
	RdpNames Names;
	CLIENTENTRY *pEntries;		//By directory, and then by name.
	uint uEntries;
	uint uRoom;
	JOB *pJobs;
	uint uJobs;
	uint uGeneration;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
