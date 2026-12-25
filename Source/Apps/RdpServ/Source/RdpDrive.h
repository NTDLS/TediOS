////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPDRIVE_H_
#define _RDPSERV_RDPDRIVE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    One drive of the client as a drive of TediOS, with a DriveServer. What applications here want becomes one or several requests to the client: "Server
        Drive I/O Request" of the document MS-RDPEFS. They have the shape of those that a file system of Windows gets.

    Several can wait for their answers at once, and the thread of the session never waits for one of them. A job is what one application wants.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "RdpChannel.h"
#include "RdpNames.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DRIVE_JOBS			64		//At once. More wait in the kernel.
#define DRIVE_LISTS			8		//Directories that are being read.

class RdpDrive {
public:
	RdpDrive(RdpChannel *pNewChannel, const RDPTIMEZONE *pNewZone, uint uNewDevice);
	~RdpDrive(void);

	bool Create(const char *sName, char cWantedLetter);
	char Letter(void) const { return this->Server.Letter(); }
	uint Device(void) const { return this->uDevice; }

	void Update(byte *pData);									//Takes what applications want. pData has DRIVE_MAX_DATA bytes, for this only.
	void Complete(uint uNumber, uint uStatus, RdpReader *pIn);	//An answer of the client. uNumber is as in the request.
	bool IsBusy(void) const { return this->uJobs > 0; }

private:
	RdpDrive(const RdpDrive &);
	RdpDrive &operator=(const RdpDrive &);

	enum JOBSTEP {
		STEP_OPEN,				//The client opens the file or directory.
		STEP_WORK,
		STEP_CLOSE
	};

	//A directory that was read. The kernel asks for it in parts.
	typedef struct _tag_Listing {
		char *sPath;			//NULL if this one is not used.
		SYSFILEINFO *pInfos;
		uint uCount;
		uint uRoom;
		uint uUsedAt;
	} LISTING;

	typedef struct _tag_Drive_Job {
		bool bUsed;
		uint uGeneration;		//So that a late answer is not taken for one of the next job.
		DRIVEREQUEST Request;
		bool bAnswered;			//Nobody waits any more.
		uint uStep;
		uint uWaiting;			//For so many answers of the client.
		uint uSince;			//The last one, or the start.
		uint uError;
		uint uRetries;
		uint uRetryAt;			//When to try it again, 0 for not.
		bool bOpen;				//uFile has to be closed at the end.
		uint uFile;				//The number of the client.
		byte *pData;
		uint uPartBytes[4];		//What came of each part.
		SYSFILEINFO Info;
		LISTING List;
	} JOB;

	//Requests to the client:
	bool Begin(RdpWriter *pWriter, JOB *pJob, uint uPart, uint uFunction, uint uMinor, uint uFile);
	void Send(JOB *pJob, const RdpWriter *pWriter);
	void SendOpen(JOB *pJob, uint uAccess, uint uDisposition, uint uOptions);
	void SendClose(JOB *pJob, uint uFile);
	void SendQuery(JOB *pJob, uint uPart, uint uFunction, uint uKind);
	void SendSet(JOB *pJob, uint uKind, const RdpWriter *pBody);
	void SendList(JOB *pJob, bool bFirst);
	void SendReads(JOB *pJob);
	void SendWrites(JOB *pJob, const byte *pData);

	void Start(JOB *pJob, const byte *pData);
	void Opened(JOB *pJob);
	void Work(JOB *pJob, uint uPart, RdpReader *pIn);
	void ReadList(JOB *pJob, RdpReader *pIn);
	bool AddToList(JOB *pJob, RdpReader *pEntry);
	bool AnswerFromList(JOB *pJob);
	void KeepList(JOB *pJob);
	void Finish(JOB *pJob, uint uError);	//Answers, and closes what is open.
	void FinishOpen(JOB *pJob, ui64 uSize);
	void Free(JOB *pJob);
	void AskForSpace(void);
	static void FreeList(LISTING *pList);

	JOB *NewJob(void);
	uint *FileOf(uint uFile);				//The number of the client, NULL if there is no such file.

	RdpChannel *pChannel;
	const RDPTIMEZONE *pZone;
	uint uDevice;
	DriveServer Server;
	RdpNames Names;

	JOB *pJobs;								//DRIVE_JOBS of them.
	uint uJobs;
	uint uGeneration;
	LISTING Lists[DRIVE_LISTS];

	typedef struct _tag_Client_File {
		bool bUsed;
		uint uFile;
	} CLIENTFILE;

	CLIENTFILE *pFiles;						//The number that the kernel has is the place here, plus one.
	uint uFiles;
	uint uSpaceAt;							//When the free space was asked for.
	bool bSpaceChanged;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
