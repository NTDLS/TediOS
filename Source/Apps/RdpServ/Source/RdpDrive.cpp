////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPDRIVE_CPP_
#define _RDPSERV_RDPDRIVE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpDrive.h. The names in quotes are those of the documents MS-RDPEFS and MS-FSCC.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Text/TextBuffer.h"
#include "RdpDrive.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEVICE_REQUEST		0x49524472		//"RDPDR_CTYP_CORE" and "PAKID_CORE_DEVICE_IOREQUEST"

//Functions, "IRP_MJ_*"
#define DO_OPEN				0x00
#define DO_CLOSE			0x02
#define DO_READ				0x03
#define DO_WRITE			0x04
#define DO_QUERY			0x05
#define DO_SET				0x06
#define DO_QUERY_VOLUME		0x0A
#define DO_DIRECTORY		0x0C
#define DIRECTORY_LIST		0x01			//"IRP_MN_QUERY_DIRECTORY"

//What a query or a change is about, "FileInformationClass"
#define KIND_LIST			3				//"FileBothDirectoryInformation"
#define KIND_BASIC			4
#define KIND_STANDARD		5
#define KIND_RENAME			10
#define KIND_DELETE			13				//"FileDispositionInformation"
#define KIND_END			20
#define KIND_VOLUME_SPACE	7				//"FileFsFullSizeInformation"

//"DesiredAccess"
#define ACCESS_READ			0x00120089
#define ACCESS_WRITE		0x00120116
#define ACCESS_LIST			0x00100001
#define ACCESS_DELETE		0x00110000
#define ACCESS_LOOK			0x00100080		//Only attributes and times. That works while another application has the file.
#define ACCESS_CHANGE		0x00100100
#define SHARE_ALL			7

//"CreateDisposition"
#define WHEN_THERE			1
#define WHEN_NEW			2
#define WHEN_ANY			3				//Makes it if it is not there.
#define EMPTY_WHEN_ANY		5

//"CreateOptions"
#define ONLY_DIRECTORY		0x00000021		//With "FILE_SYNCHRONOUS_IO_NONALERT", as all of these.
#define ONLY_FILE			0x00000060
#define FILE_OR_DIRECTORY	0x00000020

#define WINDOWS_READONLY	0x01
#define WINDOWS_DIRECTORY	0x10

#define STATUS_NO_MORE		0x80000006
#define STATUS_NO_FILE		0xC000000F
#define STATUS_FAILED		0xC0000001		//"STATUS_UNSUCCESSFUL"
#define STATUS_NO_RESOURCES	0xC000009A		//The client of Windows says this when another process has the file that gets another name,
#define RETRY_COUNT			10				//	like a virus scanner that looks at each new file. That is over soon.
#define RETRY_TIME			50				//Milliseconds

#define REQUEST_HEADER		24
#define REQUEST_REST		32				//What follows the header, at least. Shorter ones end with zeros.
#define PART_BYTES			(64 * 1024)		//Of reading and writing. Four parts are DRIVE_MAX_DATA.
#define PATH_BYTES			(2 * (APPLICATION_MAX_PATH + 1024))
#define LIST_ENTRY			93				//Bytes of an entry before its name.

//The number of a request has the job, the part and the generation.
#define JOB_BITS			6
#define PART_BITS			2

#define CLIENT_TIME			45000			//Milliseconds until a request has failed. The client can have to start a disk first.
#define SPACE_TIME			3000			//Between two questions for the free space, and only after something was written.
#define MAX_LIST			(1024 * 1024)	//Files in a directory.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What Windows says for a function that has failed can be the name of the reason, or only that it has failed.
static uint ErrorOf(uint uStatus, uint uType)
{
	if(uStatus == STATUS_FAILED)
	{
		return (uType == DRIVE_DELETEDIRECTORY) ? SFSERROR_NOT_EMPTY : SFSERROR_DISK_ERROR; //All that its own client says about a directory with files.
	}
	switch(uStatus)
	{
		case 0:				return SFSERROR_NONE;
		case 0xC000000F:							//"STATUS_NO_SUCH_FILE"
		case 0xC0000034:	return SFSERROR_NOT_FOUND;
		case 0xC000003A:	return SFSERROR_PATH_NOT_FOUND;
		case 0xC0000035:	return SFSERROR_EXISTS;
		case 0xC0000033:
		case 0xC0000039:
		case 0xC000003B:	return SFSERROR_INVALID_NAME;
		case 0xC0000043:							//"STATUS_SHARING_VIOLATION"
		case 0xC0000054:
		case STATUS_NO_RESOURCES:
		case 0xC0000056:	return SFSERROR_IN_USE;
		case 0xC00000BA:	return SFSERROR_IS_DIRECTORY;
		case 0xC0000103:	return SFSERROR_NOT_DIRECTORY;
		case 0xC0000101:	return SFSERROR_NOT_EMPTY;
		case 0xC0000022:							//"STATUS_ACCESS_DENIED"
		case 0xC0000061:	return SFSERROR_NOT_ALLOWED;
		case 0xC00000A2:							//"STATUS_MEDIA_WRITE_PROTECTED"
		case 0xC0000121:	return SFSERROR_READ_ONLY;
		case 0xC000007F:	return SFSERROR_DISK_FULL;
		case 0xC0000013:							//"STATUS_NO_MEDIA_IN_DEVICE"
		case 0xC00000A3:	return SFSERROR_NO_DISC;
		case 0xC00000D4:	return SFSERROR_NOT_SAME_DISK;
		case 0xC000011F:	return SFSERROR_TOO_MANY_FILES;
	}
	return SFSERROR_DISK_ERROR;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpDrive::RdpDrive(RdpChannel *pNewChannel, const RDPTIMEZONE *pNewZone, uint uNewDevice)
{
	this->pChannel = pNewChannel;
	this->pZone = pNewZone;
	this->uDevice = uNewDevice;
	this->pJobs = (JOB *)calloc(DRIVE_JOBS, sizeof(JOB));
	this->uJobs = 0;
	this->uGeneration = 0;
	memset(this->Lists, 0, sizeof(this->Lists));
	this->pFiles = NULL;
	this->uFiles = 0;
	this->uSpaceAt = 0;
	this->bSpaceChanged = true;
}

RdpDrive::~RdpDrive(void)
{
	this->Server.Remove(); //Everybody who waits gets an error.
	for(uint uJob = 0; this->pJobs && uJob < DRIVE_JOBS; uJob++)
	{
		if(this->pJobs[uJob].bUsed)
		{
			this->Free(&this->pJobs[uJob]);
		}
	}
	for(uint uList = 0; uList < DRIVE_LISTS; uList++)
	{
		FreeList(&this->Lists[uList]);
	}
	free(this->pJobs);
	free(this->pFiles);
}

bool RdpDrive::Create(const char *sName, char cWantedLetter)
{
	return this->pJobs && this->Server.Create(sName, cWantedLetter);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpDrive::JOB *RdpDrive::NewJob(void)
{
	for(uint uJob = 0; uJob < DRIVE_JOBS; uJob++)
	{
		JOB *pJob = &this->pJobs[uJob];
		if(!pJob->bUsed)
		{
			memset(pJob, 0, sizeof(*pJob));
			pJob->bUsed = true;
			pJob->uGeneration = ++this->uGeneration & (0xFFFFFFFFu >> (JOB_BITS + PART_BITS));
			pJob->uSince = GetTickCount();
			this->uJobs++;
			return pJob;
		}
	}
	return NULL;
}

void RdpDrive::FreeList(LISTING *pList)
{
	free(pList->sPath);
	free(pList->pInfos);
	memset(pList, 0, sizeof(*pList));
}

void RdpDrive::Free(JOB *pJob)
{
	FreeList(&pJob->List);
	free(pJob->pData);
	pJob->pData = NULL;
	pJob->bUsed = false;
	this->uJobs--;
}

uint *RdpDrive::FileOf(uint uFile)
{
	return (uFile && uFile <= this->uFiles && this->pFiles[uFile - 1].bUsed) ? &this->pFiles[uFile - 1].uFile : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The start of a request. What follows it is added by the caller.
bool RdpDrive::Begin(RdpWriter *pWriter, JOB *pJob, uint uPart, uint uFunction, uint uMinor, uint uFile)
{
	pWriter->Dword(DEVICE_REQUEST);
	pWriter->Dword(this->uDevice);
	pWriter->Dword(uFile);
	pWriter->Dword((((pJob->uGeneration << PART_BITS) | uPart) << JOB_BITS) | (uint)(pJob - this->pJobs));
	pWriter->Dword(uFunction);
	pWriter->Dword(uMinor);
	return !pWriter->Failed();
}

//Without memory, the job fails at once: nothing would answer it.
void RdpDrive::Send(JOB *pJob, const RdpWriter *pWriter)
{
	if(this->pChannel->Add(pWriter))
	{
		pJob->uWaiting++;
		pJob->uSince = GetTickCount();
	}
	else{
		pJob->uError = SFSERROR_NO_MEMORY;
	}
}

void RdpDrive::SendOpen(JOB *pJob, uint uAccess, uint uDisposition, uint uOptions)
{
	byte Message[REQUEST_HEADER + REQUEST_REST + PATH_BYTES];
	RdpWriter Writer(Message, sizeof(Message));
	this->Begin(&Writer, pJob, 0, DO_OPEN, 0, 0);
	Writer.Dword(uAccess);
	Writer.Long(0);				//How large it will become.
	Writer.Dword(0);			//Attributes
	Writer.Dword(SHARE_ALL);
	Writer.Dword(uDisposition);
	Writer.Dword(uOptions);
	const uint uLengthAt = Writer.Length();
	Writer.Dword(0);
	this->Names.ToWindows((pJob->Request.uType == DRIVE_GETFREE) ? "\\" : pJob->Request.sPath, &Writer);
	Writer.Word(0);
	Writer.SetWord(uLengthAt, Writer.Length() - uLengthAt - 4);
	pJob->uStep = STEP_OPEN;
	this->Send(pJob, &Writer);
	if(pJob->uError)
	{
		this->Finish(pJob, Writer.Failed() ? (uint)SFSERROR_INVALID_NAME : pJob->uError);
	}
}

void RdpDrive::SendClose(JOB *pJob, uint uFile)
{
	byte Message[REQUEST_HEADER + REQUEST_REST];
	RdpWriter Writer(Message, sizeof(Message));
	this->Begin(&Writer, pJob, 0, DO_CLOSE, 0, uFile);
	Writer.Zeros(32);
	this->Send(pJob, &Writer);
}

//DO_QUERY or DO_QUERY_VOLUME.
void RdpDrive::SendQuery(JOB *pJob, uint uPart, uint uFunction, uint uKind)
{
	byte Message[REQUEST_HEADER + REQUEST_REST];
	RdpWriter Writer(Message, sizeof(Message));
	this->Begin(&Writer, pJob, uPart, uFunction, 0, pJob->uFile);
	Writer.Dword(uKind);
	Writer.Dword(0);
	Writer.Zeros(24);
	this->Send(pJob, &Writer);
}

void RdpDrive::SendSet(JOB *pJob, uint uKind, const RdpWriter *pBody)
{
	byte Message[REQUEST_HEADER + REQUEST_REST + PATH_BYTES];
	RdpWriter Writer(Message, sizeof(Message));
	this->Begin(&Writer, pJob, 0, DO_SET, 0, pJob->uFile);
	Writer.Dword(uKind);
	Writer.Dword(pBody->Length());
	Writer.Zeros(24);
	Writer.Bytes(pBody->Data(), pBody->Length());
	this->Send(pJob, &Writer);
	if(pJob->uError)
	{
		this->Finish(pJob, pJob->uError);
	}
}

//The first time with a pattern for the names, and then for the next ones.
void RdpDrive::SendList(JOB *pJob, bool bFirst)
{
	byte Message[REQUEST_HEADER + REQUEST_REST + PATH_BYTES];
	RdpWriter Writer(Message, sizeof(Message));
	this->Begin(&Writer, pJob, 0, DO_DIRECTORY, DIRECTORY_LIST, pJob->uFile);
	Writer.Dword(KIND_LIST);
	Writer.Byte(bFirst ? 1 : 0);
	const uint uLengthAt = Writer.Length();
	Writer.Dword(0);
	Writer.Zeros(23);
	if(bFirst)
	{
		const uint uStart = Writer.Length();
		this->Names.ToWindows(pJob->Request.sPath, &Writer);
		if(pJob->Request.sPath[1])
		{
			Writer.Word('\\');
		}
		Writer.Word('*');
		Writer.Word(0);
		Writer.SetWord(uLengthAt, Writer.Length() - uStart);
	}
	this->Send(pJob, &Writer);
	if(pJob->uError)
	{
		this->Finish(pJob, pJob->uError);
	}
}

//In parts, which are all on the way at once.
void RdpDrive::SendReads(JOB *pJob)
{
	const DRIVEREQUEST *pRequest = &pJob->Request;
	pJob->pData = (byte *)malloc(pRequest->uBytes);
	pJob->uError = pJob->pData ? pJob->uError : (uint)SFSERROR_NO_MEMORY;
	for(uint uAt = 0, uPart = 0; uAt < pRequest->uBytes && !pJob->uError; uAt += PART_BYTES, uPart++)
	{
		byte Message[REQUEST_HEADER + REQUEST_REST];
		RdpWriter Writer(Message, sizeof(Message));
		this->Begin(&Writer, pJob, uPart, DO_READ, 0, pJob->uFile);
		Writer.Dword((pRequest->uBytes - uAt < PART_BYTES) ? pRequest->uBytes - uAt : PART_BYTES);
		Writer.Long(pRequest->uPosition + uAt);
		Writer.Zeros(20);
		this->Send(pJob, &Writer);
	}
}

void RdpDrive::SendWrites(JOB *pJob, const byte *pData)
{
	const DRIVEREQUEST *pRequest = &pJob->Request;
	for(uint uAt = 0, uPart = 0; uAt < pRequest->uBytes && !pJob->uError; uAt += PART_BYTES, uPart++)
	{
		const uint uBytes = (pRequest->uBytes - uAt < PART_BYTES) ? pRequest->uBytes - uAt : PART_BYTES;
		const uint uRoom = REQUEST_HEADER + REQUEST_REST + uBytes;
		byte *pMessage = (byte *)malloc(uRoom);
		if(!pMessage)
		{
			pJob->uError = SFSERROR_NO_MEMORY;
			return;
		}
		RdpWriter Writer(pMessage, uRoom);
		this->Begin(&Writer, pJob, uPart, DO_WRITE, 0, pJob->uFile);
		Writer.Dword(uBytes);
		Writer.Long(pRequest->uPosition + uAt);
		Writer.Zeros(20);
		Writer.Bytes(pData + uAt, uBytes);
		if(this->pChannel->AddOwn(pMessage, Writer.Length()))
		{
			pJob->uWaiting++;
		}
		else{
			pJob->uError = SFSERROR_NO_MEMORY;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpDrive::Update(byte *pData)
{
	const uint uNow = GetTickCount();
	for(uint uJob = 0; this->uJobs && uJob < DRIVE_JOBS; uJob++)
	{
		JOB *pJob = &this->pJobs[uJob];
		if(pJob->bUsed && pJob->uRetryAt && (int)(uNow - pJob->uRetryAt) >= 0)
		{
			pJob->uRetryAt = 0;
			this->Opened(pJob);
		}
		if(pJob->bUsed && !pJob->bAnswered && uNow - pJob->uSince > CLIENT_TIME)
		{
			//The job stays until the client answers, to close the file that it opens.
			this->Server.Fail(pJob->Request.uId, SFSERROR_DISK_ERROR);
			pJob->bAnswered = true;
		}
	}
	if(this->bSpaceChanged && uNow - this->uSpaceAt > SPACE_TIME)
	{
		this->AskForSpace();
	}
	while(this->uJobs < DRIVE_JOBS)
	{
		JOB *pJob = this->NewJob();
		if(!this->Server.Next(&pJob->Request, pData, 0))
		{
			this->Free(pJob);
			return;
		}
		this->Start(pJob, pData);
	}
}

//For the list of disks, which does not ask. An application does not wait for this.
void RdpDrive::AskForSpace(void)
{
	JOB *pJob = this->NewJob();
	if(pJob)
	{
		this->uSpaceAt = GetTickCount();
		this->bSpaceChanged = false;
		pJob->Request.uType = DRIVE_GETFREE;
		pJob->bAnswered = true;
		this->SendOpen(pJob, ACCESS_LOOK, WHEN_THERE, ONLY_DIRECTORY);
	}
}

void RdpDrive::Start(JOB *pJob, const byte *pData)
{
	const DRIVEREQUEST *pRequest = &pJob->Request;
	const uint uMode = pRequest->uMode;
	const uint *pFile = this->FileOf(pRequest->uFile);
	pJob->uFile = pFile ? *pFile : 0;
	pJob->uStep = STEP_WORK;
	switch(pRequest->uType)
	{
		case DRIVE_OPEN:
			this->bSpaceChanged = this->bSpaceChanged || (uMode & FILE_WRITE);
			this->SendOpen(pJob, ((uMode & FILE_READ) ? ACCESS_READ : 0) | ((uMode & FILE_WRITE) ? ACCESS_WRITE : 0),
				!(uMode & FILE_CREATE) ? WHEN_THERE : (uMode & FILE_TRUNCATE) ? EMPTY_WHEN_ANY : WHEN_ANY, ONLY_FILE);
			return;
		case DRIVE_GETINFO:
			this->SendOpen(pJob, ACCESS_LOOK, WHEN_THERE, FILE_OR_DIRECTORY);
			return;
		case DRIVE_DELETE:
			this->bSpaceChanged = true;
			this->SendOpen(pJob, ACCESS_DELETE, WHEN_THERE, ONLY_FILE);
			return;
		case DRIVE_MAKEDIRECTORY:
			this->SendOpen(pJob, ACCESS_LIST, WHEN_NEW, ONLY_DIRECTORY);
			return;
		case DRIVE_DELETEDIRECTORY:
			this->SendOpen(pJob, ACCESS_DELETE, WHEN_THERE, ONLY_DIRECTORY);
			return;
		case DRIVE_READDIRECTORY:
			if(!pRequest->uPosition || !this->AnswerFromList(pJob))
			{
				this->SendOpen(pJob, ACCESS_LIST, WHEN_THERE, ONLY_DIRECTORY);
			}
			return;
		case DRIVE_RENAME:
			this->SendOpen(pJob, ACCESS_DELETE, WHEN_THERE, FILE_OR_DIRECTORY);
			return;
		case DRIVE_SETTIME:
			this->SendOpen(pJob, ACCESS_CHANGE, WHEN_THERE, FILE_OR_DIRECTORY);
			return;
		case DRIVE_GETFREE:
			this->SendOpen(pJob, ACCESS_LOOK, WHEN_THERE, ONLY_DIRECTORY);
			return;
	}

	//The others are about a file that is open.
	if(!pFile)
	{
		this->Finish(pJob, SFSERROR_INVALID_PARAMETER);
		return;
	}
	byte Body[8];
	RdpWriter Writer(Body, sizeof(Body));
	switch(pRequest->uType)
	{
		case DRIVE_CLOSE:
			this->pFiles[pRequest->uFile - 1].bUsed = false;
			this->SendClose(pJob, pJob->uFile);
			break;
		case DRIVE_READ:
			this->SendReads(pJob);
			break;
		case DRIVE_WRITE:
			this->bSpaceChanged = true;
			this->SendWrites(pJob, pData);
			break;
		case DRIVE_GETSIZE:
			this->SendQuery(pJob, 0, DO_QUERY, KIND_STANDARD);
			break;
		case DRIVE_SETSIZE:
			this->bSpaceChanged = true;
			Writer.Long(pRequest->uPosition);
			this->SendSet(pJob, KIND_END, &Writer);
			return;
	}
	if(!pJob->uWaiting) //DRIVE_SYNC, for which there is no request, nothing to read or write, or no memory.
	{
		this->Finish(pJob, pJob->uError);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Answers whoever waits. Then the job is only there to close its file, and for answers that are still on the way.
void RdpDrive::Finish(JOB *pJob, uint uError)
{
	if(!pJob->bAnswered)
	{
		if(uError)
		{
			this->Server.Fail(pJob->Request.uId, uError);
		}
		else{
			uint uBytes = 0;
			for(uint uPart = 0; uPart < (1 << PART_BITS); uPart++)
			{
				uBytes += pJob->uPartBytes[uPart];
				if(pJob->uPartBytes[uPart] < PART_BYTES)
				{
					break; //The end of the file. What comes after a gap does not count.
				}
			}
			this->Server.Answer(pJob->Request.uId, 0, 0, pJob->pData, uBytes);
		}
		pJob->bAnswered = true;
	}
	if(pJob->bOpen)
	{
		pJob->bOpen = false;
		pJob->uStep = STEP_CLOSE;
		this->SendClose(pJob, pJob->uFile);
	}
	if(!pJob->uWaiting)
	{
		this->Free(pJob);
	}
}

//Gives an open file to the kernel, instead of closing it.
void RdpDrive::FinishOpen(JOB *pJob, ui64 uSize)
{
	uint uFile = 0;
	while(uFile < this->uFiles && this->pFiles[uFile].bUsed)
	{
		uFile++;
	}
	if(uFile == this->uFiles)
	{
		const uint uNew = this->uFiles ? this->uFiles * 2 : 32;
		CLIENTFILE *pNew = (CLIENTFILE *)realloc(this->pFiles, uNew * sizeof(CLIENTFILE));
		if(!pNew)
		{
			this->Finish(pJob, SFSERROR_TOO_MANY_FILES);
			return;
		}
		memset(pNew + this->uFiles, 0, (uNew - this->uFiles) * sizeof(CLIENTFILE));
		this->pFiles = pNew;
		this->uFiles = uNew;
	}
	this->pFiles[uFile].uFile = pJob->uFile;
	this->pFiles[uFile].bUsed = this->Server.Answer(pJob->Request.uId, uFile + 1, uSize);
	pJob->bOpen = !this->pFiles[uFile].bUsed; //When nobody waits any more.
	pJob->bAnswered = true;
	this->Finish(pJob, SFSERROR_NONE);
}

void RdpDrive::Complete(uint uNumber, uint uStatus, RdpReader *pIn)
{
	JOB *pJob = &this->pJobs[uNumber & (DRIVE_JOBS - 1)];
	const uint uPart = (uNumber >> JOB_BITS) & ((1 << PART_BITS) - 1);
	if(!pJob->bUsed || !pJob->uWaiting || pJob->uGeneration != uNumber >> (JOB_BITS + PART_BITS))
	{
		return;
	}
	pJob->uWaiting--;
	pJob->uSince = GetTickCount();
	if(pJob->uStep == STEP_OPEN && !uStatus)
	{
		pJob->uFile = pIn->Dword();
		pJob->bOpen = true;
	}
	const bool bInternal = pJob->Request.uType == DRIVE_GETFREE;
	if(pJob->uStep == STEP_CLOSE || pJob->Request.uType == DRIVE_CLOSE || (pJob->bAnswered && !bInternal))
	{
		if(!pJob->uWaiting)
		{
			this->Finish(pJob, SFSERROR_NONE);
		}
		return;
	}
	if(pJob->uStep == STEP_OPEN)
	{
		if(uStatus)
		{
			this->Finish(pJob, ErrorOf(uStatus, DRIVE_OPEN));
			return;
		}
		pJob->uStep = STEP_WORK;
		this->Opened(pJob);
		return;
	}

	const bool bIsList = pJob->Request.uType == DRIVE_READDIRECTORY;
	if(bIsList && (uStatus == STATUS_NO_MORE || uStatus == STATUS_NO_FILE))
	{
		this->KeepList(pJob);
		return;
	}
	if(uStatus == STATUS_NO_RESOURCES && pJob->Request.uType == DRIVE_RENAME && pJob->uRetries < RETRY_COUNT)
	{
		pJob->uRetries++;
		pJob->uRetryAt = (GetTickCount() + RETRY_TIME) | 1;
		return;
	}
	if(uStatus)
	{
		pJob->uError = pJob->uError ? pJob->uError : ErrorOf(uStatus, pJob->Request.uType);
	}
	else{
		this->Work(pJob, uPart, pIn);
		if(bIsList)
		{
			return;
		}
	}
	if(!pJob->uWaiting && pJob->bUsed)
	{
		this->Finish(pJob, pJob->uError);
	}
}

//The client has opened the file or directory of the path.
void RdpDrive::Opened(JOB *pJob)
{
	byte Body[PATH_BYTES + 8];
	RdpWriter Writer(Body, sizeof(Body));
	switch(pJob->Request.uType)
	{
		case DRIVE_OPEN:
			//"FILE_OVERWRITE" would do this at once, but the client of Windows refuses it.
			if((pJob->Request.uMode & (FILE_TRUNCATE | FILE_CREATE)) == FILE_TRUNCATE)
			{
				Writer.Long(0);
				this->SendSet(pJob, KIND_END, &Writer);
				return;
			}
			this->SendQuery(pJob, 1, DO_QUERY, KIND_STANDARD);
			break;
		case DRIVE_GETINFO:
			this->SendQuery(pJob, 0, DO_QUERY, KIND_BASIC);
			this->SendQuery(pJob, 1, DO_QUERY, KIND_STANDARD);
			break;
		case DRIVE_DELETE:
		case DRIVE_DELETEDIRECTORY:
			Writer.Byte(1);
			this->SendSet(pJob, KIND_DELETE, &Writer);
			return;
		case DRIVE_READDIRECTORY:
			this->SendList(pJob, true);
			return;
		case DRIVE_RENAME:
			Writer.Byte(0);			//Do not replace another file.
			Writer.Byte(0);
			Writer.Dword(0);
			this->Names.ToWindows(pJob->Request.sNewPath, &Writer);
			Writer.SetWord(2, Writer.Length() - 6);
			this->SendSet(pJob, KIND_RENAME, &Writer);
			return;
		case DRIVE_SETTIME:
			Writer.Long(0);			//These stay as they are.
			Writer.Long(0);
			Writer.Long(RdpTimes::ToWindows(&pJob->Request.Time, this->pZone));
			Writer.Long(0);
			Writer.Dword(0);
			this->SendSet(pJob, KIND_BASIC, &Writer);
			return;
		case DRIVE_GETFREE:
			this->SendQuery(pJob, 0, DO_QUERY_VOLUME, KIND_VOLUME_SPACE);
			break;
	}
	if(!pJob->uWaiting || pJob->uError)
	{
		this->Finish(pJob, pJob->uError);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint AttributesOf(uint uWindows)
{
	return FILEATTRIB_USED | ((uWindows & WINDOWS_DIRECTORY) ? FILEATTRIB_DIRECTORY : 0)
		| (((uWindows & WINDOWS_READONLY) && !(uWindows & WINDOWS_DIRECTORY)) ? FILEATTRIB_READONLY : 0); //For a directory, it means something else.
}

//An answer without an error, to something else than opening and closing. Complete() finishes the job when all have come.
void RdpDrive::Work(JOB *pJob, uint uPart, RdpReader *pIn)
{
	const DRIVEREQUEST *pRequest = &pJob->Request;
	const uint uLength = pIn->Dword();
	switch(pRequest->uType)
	{
		case DRIVE_READ:
		{
			const uint uAt = uPart * PART_BYTES;
			const uint uMost = (pRequest->uBytes - uAt < PART_BYTES) ? pRequest->uBytes - uAt : PART_BYTES;
			const byte *pData = pIn->Bytes(uLength);
			if(uAt >= pRequest->uBytes || uLength > uMost || !pData)
			{
				pJob->uError = SFSERROR_DISK_ERROR;
				return;
			}
			memcpy(pJob->pData + uAt, pData, uLength);
			pJob->uPartBytes[uPart] = uLength;
			return;
		}
		case DRIVE_WRITE:
			pJob->uPartBytes[uPart] = (uLength <= PART_BYTES) ? uLength : PART_BYTES;
			return;
		case DRIVE_OPEN:
			if(uPart == 0) //It is empty now.
			{
				this->SendQuery(pJob, 1, DO_QUERY, KIND_STANDARD);
				return;
			}
			//Falls through.
		case DRIVE_GETSIZE:
		{
			pIn->Skip(8);			//What it takes on the disk.
			const ui64 uSize = pIn->Long();
			if(pIn->Failed())
			{
				pJob->uError = SFSERROR_DISK_ERROR;
			}
			else if(pRequest->uType == DRIVE_OPEN && !pJob->bAnswered)
			{
				this->FinishOpen(pJob, uSize);
			}
			else if(!pJob->bAnswered)
			{
				this->Server.Answer(pRequest->uId, 0, uSize);
				pJob->bAnswered = true;
			}
			return;
		}
		case DRIVE_GETINFO:
			if(uPart == 1)
			{
				pIn->Skip(8);
				pJob->Info.uSize = pIn->Long();
			}
			else{
				RdpTimes::FromWindows(pIn->Long(), this->pZone, &pJob->Info.Created);
				pIn->Skip(8);
				RdpTimes::FromWindows(pIn->Long(), this->pZone, &pJob->Info.Modified);
				pIn->Skip(8);
				pJob->Info.uAttributes = AttributesOf(pIn->Dword());
			}
			pJob->uError = pIn->Failed() ? (uint)SFSERROR_DISK_ERROR : pJob->uError;
			if(!pJob->uWaiting && !pJob->uError)
			{
				strcpy(pJob->Info.sName, pRequest->sPath + LastIndexOf(pRequest->sPath, '\\') + 1);
				this->Server.Answer(pRequest->uId, 0, 0, &pJob->Info, sizeof(SYSFILEINFO));
				pJob->bAnswered = true;
			}
			return;
		case DRIVE_READDIRECTORY:
		{
			RdpReader Part = pIn->Part(uLength);
			this->ReadList(pJob, &Part);
			return;
		}
		case DRIVE_GETFREE:
		{
			const ui64 uTotal = pIn->Long();
			const ui64 uFree = pIn->Long();
			pIn->Skip(8);
			const ui64 uUnit = (ui64)pIn->Dword() * pIn->Dword();
			if(pIn->Failed())
			{
				pJob->uError = SFSERROR_DISK_ERROR;
				return;
			}
			this->Server.SetSpace(uTotal * uUnit, uFree * uUnit);
			if(!pJob->bAnswered)
			{
				this->Server.Answer(pRequest->uId, 0, uFree * uUnit);
				pJob->bAnswered = true;
			}
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Some of the files of a directory. Windows sends one each time, but there can be more. Then this asks for the next ones.
void RdpDrive::ReadList(JOB *pJob, RdpReader *pIn)
{
	uint uNext;
	do {
		RdpReader Entry = *pIn;
		uNext = Entry.Dword();
		if(!this->AddToList(pJob, &Entry))
		{
			this->Finish(pJob, SFSERROR_DISK_ERROR);
			return;
		}
		pIn->Skip(uNext);
	} while(uNext);
	this->SendList(pJob, false);
}

//False if it is damaged, or there are too many. A name that TediOS can not have at all is left out.
bool RdpDrive::AddToList(JOB *pJob, RdpReader *pEntry)
{
	LISTING *pList = &pJob->List;
	if(pList->uCount == pList->uRoom)
	{
		const uint uNew = pList->uRoom ? pList->uRoom * 2 : 64;
		SYSFILEINFO *pNew = (uNew <= MAX_LIST) ? (SYSFILEINFO *)realloc(pList->pInfos, uNew * sizeof(SYSFILEINFO)) : NULL;
		if(!pNew)
		{
			return false;
		}
		pList->pInfos = pNew;
		pList->uRoom = uNew;
	}
	SYSFILEINFO *pInfo = &pList->pInfos[pList->uCount];
	pEntry->Skip(4);
	RdpTimes::FromWindows(pEntry->Long(), this->pZone, &pInfo->Created);
	pEntry->Skip(8);
	RdpTimes::FromWindows(pEntry->Long(), this->pZone, &pInfo->Modified);
	pEntry->Skip(8);
	pInfo->uSize = pEntry->Long();
	pEntry->Skip(8);
	pInfo->uAttributes = AttributesOf(pEntry->Dword());
	const uint uName = pEntry->Dword();
	pEntry->Skip(4 + 1 + 24);	//The short name of old applications.
	const byte *pName = pEntry->Bytes(uName);
	if(!pName)
	{
		return false;
	}
	pInfo->uSize = (pInfo->uAttributes & FILEATTRIB_DIRECTORY) ? 0 : pInfo->uSize;
	pList->uCount += this->Names.FromWindows(pJob->Request.sPath, pName, uName / 2, pInfo->sName) ? 1 : 0;
	return true;
}

//The directory was read. It takes the place of the one that was not used for the longest time.
void RdpDrive::KeepList(JOB *pJob)
{
	const uint uNow = GetTickCount();
	LISTING *pPlace = &this->Lists[0];
	for(uint uList = 0; uList < DRIVE_LISTS; uList++)
	{
		LISTING *pList = &this->Lists[uList];
		if(pList->sPath && strcmpi(pList->sPath, pJob->Request.sPath) == 0)
		{
			pPlace = pList;
			break;
		}
		if(!pList->sPath || (pPlace->sPath && uNow - pList->uUsedAt > uNow - pPlace->uUsedAt))
		{
			pPlace = pList;
		}
	}
	FreeList(pPlace);
	*pPlace = pJob->List;
	memset(&pJob->List, 0, sizeof(pJob->List));
	pPlace->sPath = CopyString(pJob->Request.sPath);
	if(!pPlace->sPath || !this->AnswerFromList(pJob))
	{
		FreeList(pPlace);
		this->Finish(pJob, SFSERROR_NO_MEMORY);
	}
}

//The part that the kernel asks for. False if the directory is not here.
bool RdpDrive::AnswerFromList(JOB *pJob)
{
	const DRIVEREQUEST *pRequest = &pJob->Request;
	for(uint uList = 0; uList < DRIVE_LISTS; uList++)
	{
		LISTING *pList = &this->Lists[uList];
		if(!pList->sPath || strcmpi(pList->sPath, pRequest->sPath) != 0)
		{
			continue;
		}
		const uint uAt = (pRequest->uPosition < pList->uCount) ? (uint)pRequest->uPosition : pList->uCount;
		const uint uRoom = pRequest->uBytes / sizeof(SYSFILEINFO);
		const uint uCount = (pList->uCount - uAt < uRoom) ? pList->uCount - uAt : uRoom;
		pList->uUsedAt = GetTickCount();
		if(!pJob->bAnswered)
		{
			this->Server.Answer(pRequest->uId, 0, uAt + uCount, pList->pInfos + uAt, uCount * sizeof(SYSFILEINFO));
			pJob->bAnswered = true;
		}
		if(!uCount)
		{
			FreeList(pList); //That was the end.
		}
		this->Finish(pJob, SFSERROR_NONE);
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
