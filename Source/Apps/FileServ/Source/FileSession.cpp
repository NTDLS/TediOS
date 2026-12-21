////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILESERV_FILESESSION_CPP_
#define _FILESERV_FILESESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What FILESERV does for a client: one function for each message of Protocol.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/SHA1/SHA1.h"
#include "FileServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FileServer::FileServer(void)
{
	memset(&this->PrintLock, 0, sizeof(this->PrintLock)); //Unlocked. A Mutex has no constructor.
	this->sPassword[0] = '\0';
}

void FileServer::SetPassword(const char *sPassword)
{
	strncpy(this->sPassword, sPassword, FILESERV_PASSWORD_SIZE - 1);
	this->sPassword[FILESERV_PASSWORD_SIZE - 1] = '\0';
}

void FileServer::OnRefused(PacketConnection *pClient)
{
	SYSNETPEER Peer;
	char sIp[IP_TEXT_SIZE] = "?";
	if(pClient->GetPeer(&Peer))
	{
		Network::FormatIp(Peer.uRemoteIp, sIp);
	}
	this->PrintLock.Lock();
	printf("Refused %s: there are %u clients already.\n", sIp, FILESERV_MAX_CLIENTS);
	this->PrintLock.Unlock();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void JoinPath(char *sOut, const char *sDirectory, const char *sName)
{
	const uint uLength = strlen(sDirectory);
	snprintf(sOut, FILESERV_PATH_SIZE, "%s%s%s", sDirectory, (uLength > 0 && sDirectory[uLength - 1] == '\\') ? "" : "\\", sName);
}

FileSession::FileSession(FileServer *pOwner)
{
	this->pOwner = pOwner;
	this->bHello = false;
	this->bLoggedIn = false;
	this->sClient[0] = '\0';
	strcpy(this->sAddress, "?");
	this->pBuffer = NULL;
	memset(this->Files, 0, sizeof(this->Files));
}

FileSession::~FileSession(void)
{
	free(this->pBuffer);
}

bool FileSession::OnOpen(void)
{
	SYSNETPEER Peer;
	if(this->Connection.GetPeer(&Peer))
	{
		Network::FormatIp(Peer.uRemoteIp, this->sAddress);
	}
	this->pBuffer = (byte *)malloc(FILESERV_MAX_READ);
	this->Connection.SetMaxSize(FILESERV_MAX_READ + 4096);
	this->Log("connected");
	return this->pBuffer != NULL;
}

void FileSession::OnClose(void)
{
	for(uint uFile = 0; uFile < FILESERV_MAX_FILES; uFile++)
	{
		if(this->Files[uFile].pFile)
		{
			this->CloseFile(&this->Files[uFile], false); //An upload that did not finish leaves nothing behind.
		}
	}
	this->Log("disconnected");
}

void FileSession::Log(const char *sText)
{
	this->pOwner->PrintLock.Lock();
	printf("[%u %s] %s\n", this->Number(), this->sAddress, sText);
	this->pOwner->PrintLock.Unlock();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSession::Send(Packet *pIn, Packet *pOut)
{
	pOut->SetId(pIn->Id());
	return this->Connection.Send(pOut);
}

bool FileSession::Ok(Packet *pIn)
{
	Packet Out(MSG_OK);
	return this->Send(pIn, &Out);
}

bool FileSession::Error(Packet *pIn, uint uCode, const char *sText)
{
	Packet Out(MSG_ERROR);
	Out.PutUInt(uCode);
	Out.PutString(sText);
	return this->Send(pIn, &Out);
}

bool FileSession::FileError(Packet *pIn, const char *sWhat, const char *sPath)
{
	char sText[FILESERV_PATH_SIZE + 128];
	snprintf(sText, sizeof(sText), "%s %s: %s", sWhat, sPath, FileSystem::LastErrorText());
	return this->Error(pIn, FileSystem::LastError(), sText);
}

//The same for copying, moving and deleting.
bool FileSession::FileError(Packet *pIn, const FILEOPERATION *pOperation)
{
	char sText[FILESERV_PATH_SIZE + 128];
	snprintf(sText, sizeof(sText), "%s %s: %s", pOperation->sFailed, pOperation->sPath, FileSystem::ErrorText(pOperation->uError));
	return this->Error(pIn, pOperation->uError, sText);
}

bool FileSession::GetPath(Packet *pIn, char *sOut)
{
	if(!pIn->GetString(sOut, FILESERV_PATH_SIZE))
	{
		return false;
	}
	//"C:\" and more: a letter, a colon and a backslash.
	const char cLetter = sOut[0];
	if(!((cLetter >= 'A' && cLetter <= 'Z') || (cLetter >= 'a' && cLetter <= 'z')) || sOut[1] != ':' || sOut[2] != '\\')
	{
		return false;
	}
	//Without a backslash at the end, but for the root.
	uint uLength = strlen(sOut);
	while(uLength > 3 && sOut[uLength - 1] == '\\')
	{
		sOut[--uLength] = '\0';
	}
	return true;
}

void FileSession::PutEntry(Packet *pOut, const SYSFILEINFO *pInfo)
{
	pOut->PutString(pInfo->sName);
	pOut->PutUInt(pInfo->uAttributes);
	pOut->PutUInt64(pInfo->uSize);
	pOut->PutBytes(&pInfo->Created, sizeof(SYSFILETIME));
	pOut->PutBytes(&pInfo->Modified, sizeof(SYSFILETIME));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSession::OnPacket(Packet *pIn)
{
	const ushort uType = pIn->Type();
	if(uType == MSG_HELLO)
	{
		return this->OnHello(pIn);
	}
	if(!this->bHello)
	{
		return this->Error(pIn, FSERROR_LOGIN, "Say MSG_HELLO first.") && false; //Not a client of ours.
	}
	if(uType == MSG_LOGIN)
	{
		return this->OnLogin(pIn);
	}
	if(!this->bLoggedIn)
	{
		return this->Error(pIn, FSERROR_LOGIN, "Log in first.");
	}
	switch(uType)
	{
		case MSG_DISKS:			return this->OnDisks(pIn);
		case MSG_LIST:			return this->OnList(pIn);
		case MSG_INFO:			return this->OnInfo(pIn);
		case MSG_CREATE_DIRECTORY:	return this->OnCreateDirectory(pIn);
		case MSG_DELETE:		return this->OnDelete(pIn);
		case MSG_MOVE:			return this->OnMove(pIn);
		case MSG_COPY:			return this->OnCopy(pIn);
		case MSG_OPEN_READ:		return this->OnOpenRead(pIn);
		case MSG_READ:			return this->OnRead(pIn);
		case MSG_OPEN_WRITE:	return this->OnOpenWrite(pIn);
		case MSG_WRITE:			return this->OnWrite(pIn);
		case MSG_CLOSE:			return this->OnClose(pIn);
		case MSG_HASH:			return this->OnHash(pIn);
		case MSG_SYSTEM:		return this->OnSystem(pIn);
	}
	return this->Error(pIn, FSERROR_UNKNOWN_MESSAGE, "This message is not known.");
}

bool FileSession::OnHello(Packet *pIn)
{
	const uint uVersion = pIn->GetUInt();
	pIn->GetString(this->sClient, sizeof(this->sClient));
	if(pIn->Failed())
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_HELLO needs a version and a name.");
	}
	if(uVersion != FILESERV_VERSION)
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "This server needs version 2 of the protocol, with 64-bit sizes.");
	}
	this->bHello = true;
	const bool bPassword = this->pOwner->Password()[0] != '\0';
	this->bLoggedIn = !bPassword;
	PacketAuth::MakeChallenge(this->Challenge);

	char sText[128];
	snprintf(sText, sizeof(sText), "hello from %s, version %u", this->sClient, uVersion);
	this->Log(sText);

	Packet Out(MSG_OK);
	Out.PutUInt(FILESERV_VERSION);
	Out.PutString("TediOS FILESERV");
	Out.PutBool(bPassword);
	Out.PutBytes(this->Challenge, PACKET_CHALLENGE_SIZE);
	return this->Send(pIn, &Out);
}

bool FileSession::OnLogin(Packet *pIn)
{
	byte Answer[PACKET_ANSWER_SIZE];
	if(!pIn->GetBytes(Answer, PACKET_ANSWER_SIZE))
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_LOGIN needs the answer.");
	}
	if(this->pOwner->Password()[0] && !PacketAuth::Check(this->Challenge, this->pOwner->Password(), Answer))
	{
		this->Log("wrong password");
		PacketAuth::MakeChallenge(this->Challenge); //An answer is good only once.
		this->Error(pIn, FSERROR_WRONG_PASSWORD, "The password is wrong.");
		return false;
	}
	this->bLoggedIn = true;
	this->Log("logged in");
	return this->Ok(pIn);
}

bool FileSession::OnDisks(Packet *pIn)
{
	SYSDISKINFO Disks[26];
	const uint uCount = FileSystem::ListDisks(Disks, 26);
	Packet Out(MSG_OK);
	const uint uShown = (uCount < 26) ? uCount : 26;
	Out.PutUInt(uShown);
	for(uint uDisk = 0; uDisk < uShown; uDisk++)
	{
		Out.PutByte(Disks[uDisk].cLetter);
		Out.PutByte(Disks[uDisk].uType);
		Out.PutBool(Disks[uDisk].bReadOnly);
		Out.PutUInt64(Disks[uDisk].uCapacity);
		Out.PutUInt64(Disks[uDisk].uFree);
	}
	return this->Send(pIn, &Out);
}

bool FileSession::OnList(Packet *pIn)
{
	char sDirectory[FILESERV_PATH_SIZE];
	if(!this->GetPath(pIn, sDirectory))
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_LIST needs a complete path.");
	}
	Packet Out(MSG_OK);
	Out.PutUInt(0); //The count, filled in at the end.
	uint uCount = 0;
	uint uPosition = 0;
	SYSFILEINFO Infos[16];
	for(;;)
	{
		const uint uGot = FileSystem::ReadDirectory(sDirectory, &uPosition, Infos, 16);
		if(uGot == FILE_ERROR)
		{
			return this->FileError(pIn, "Could not read", sDirectory);
		}
		if(uGot == 0)
		{
			break;
		}
		for(uint uInfo = 0; uInfo < uGot; uInfo++)
		{
			this->PutEntry(&Out, &Infos[uInfo]);
		}
		uCount += uGot;
	}
	if(Out.Failed())
	{
		return this->Error(pIn, FSERROR_NO_MEMORY, "There is not enough memory for this directory.");
	}
	memcpy((byte *)Out.Data(), &uCount, 4);
	return this->Send(pIn, &Out);
}

bool FileSession::OnInfo(Packet *pIn)
{
	char sPath[FILESERV_PATH_SIZE];
	if(!this->GetPath(pIn, sPath))
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_INFO needs a complete path.");
	}
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		return this->FileError(pIn, "Could not find", sPath);
	}
	Packet Out(MSG_OK);
	this->PutEntry(&Out, &Info);
	return this->Send(pIn, &Out);
}

bool FileSession::OnCreateDirectory(Packet *pIn)
{
	char sPath[FILESERV_PATH_SIZE];
	if(!this->GetPath(pIn, sPath))
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_CREATE_DIRECTORY needs a complete path.");
	}
	if(!FileSystem::CreateDirectory(sPath))
	{
		return this->FileError(pIn, "Could not create", sPath);
	}
	char sText[FILESERV_PATH_SIZE + 32];
	snprintf(sText, sizeof(sText), "created %s", sPath);
	this->Log(sText);
	return this->Ok(pIn);
}

bool FileSession::OnDelete(Packet *pIn)
{
	char sPath[FILESERV_PATH_SIZE];
	if(!this->GetPath(pIn, sPath) || strlen(sPath) <= 3)
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_DELETE needs a complete path, not a disk.");
	}
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	if(!FileSystem::DeleteTree(sPath, &Operation))
	{
		return this->FileError(pIn, &Operation);
	}
	char sText[FILESERV_PATH_SIZE + 32];
	snprintf(sText, sizeof(sText), "deleted %s", sPath);
	this->Log(sText);
	return this->Ok(pIn);
}

bool FileSession::OnMove(Packet *pIn)
{
	char sFrom[FILESERV_PATH_SIZE];
	char sTo[FILESERV_PATH_SIZE];
	if(!this->GetPath(pIn, sFrom) || !this->GetPath(pIn, sTo) || strlen(sFrom) <= 3)
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_MOVE needs two complete paths.");
	}
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	if(!FileSystem::Move(sFrom, sTo, &Operation))
	{
		return this->FileError(pIn, &Operation);
	}
	char sText[2 * FILESERV_PATH_SIZE + 32];
	snprintf(sText, sizeof(sText), "moved %s to %s", sFrom, sTo);
	this->Log(sText);
	return this->Ok(pIn);
}

bool FileSession::OnCopy(Packet *pIn)
{
	char sFrom[FILESERV_PATH_SIZE];
	char sTo[FILESERV_PATH_SIZE];
	if(!this->GetPath(pIn, sFrom) || !this->GetPath(pIn, sTo) || strlen(sFrom) <= 3)
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_COPY needs two complete paths.");
	}
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sTo, &Info))
	{
		return this->Error(pIn, SFSERROR_EXISTS, "There is something with that name already.");
	}
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	if(!FileSystem::CopyTree(sFrom, sTo, &Operation))
	{
		if(Operation.uError != SFSERROR_INTO_ITSELF)
		{
			(void)FileSystem::DeleteTree(sTo); //What was copied of it.
		}
		return this->FileError(pIn, &Operation);
	}
	char sText[2 * FILESERV_PATH_SIZE + 32];
	snprintf(sText, sizeof(sText), "copied %s to %s", sFrom, sTo);
	this->Log(sText);
	return this->Ok(pIn);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reading and writing files, a piece at a time.

OPENFILE *FileSession::GetFile(Packet *pIn)
{
	const uint uHandle = pIn->GetUInt();
	if(pIn->Failed() || uHandle == 0 || uHandle > FILESERV_MAX_FILES || !this->Files[uHandle - 1].pFile)
	{
		return NULL;
	}
	return &this->Files[uHandle - 1];
}

void FileSession::CloseFile(OPENFILE *pOpen, bool bKeep)
{
	delete pOpen->pFile; //Closes it.
	pOpen->pFile = NULL;
	if(!pOpen->bWrite)
	{
		return;
	}
	if(!bKeep)
	{
		FileSystem::DeleteFile(pOpen->sTemp);
	}
}

bool FileSession::OnOpenRead(Packet *pIn)
{
	char sPath[FILESERV_PATH_SIZE];
	if(!this->GetPath(pIn, sPath))
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_OPEN_READ needs a complete path.");
	}
	uint uSlot = 0;
	while(uSlot < FILESERV_MAX_FILES && this->Files[uSlot].pFile)
	{
		uSlot++;
	}
	if(uSlot == FILESERV_MAX_FILES)
	{
		return this->Error(pIn, FSERROR_TOO_MANY_FILES, "Too many files are open.");
	}
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		return this->FileError(pIn, "Could not find", sPath);
	}
	if(Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		return this->Error(pIn, SFSERROR_IS_DIRECTORY, "That is a directory.");
	}
	File *pFile = new File();
	if(!pFile->Open(sPath, FILE_READ))
	{
		delete pFile;
		return this->FileError(pIn, "Could not open", sPath);
	}
	OPENFILE *pOpen = &this->Files[uSlot];
	memset(pOpen, 0, sizeof(OPENFILE));
	pOpen->pFile = pFile;
	strcpy(pOpen->sTarget, sPath);

	char sText[FILESERV_PATH_SIZE + 32];
	snprintf(sText, sizeof(sText), "sending %s", sPath);
	this->Log(sText);

	Packet Out(MSG_OK);
	Out.PutUInt(uSlot + 1);
	Out.PutUInt64(Info.uSize);
	return this->Send(pIn, &Out);
}

bool FileSession::OnRead(Packet *pIn)
{
	OPENFILE *pOpen = this->GetFile(pIn);
	uint uBytes = pIn->GetUInt();
	if(!pOpen || pOpen->bWrite)
	{
		return this->Error(pIn, FSERROR_BAD_HANDLE, "No file is open for reading with that handle.");
	}
	uBytes = (uBytes > FILESERV_MAX_READ) ? FILESERV_MAX_READ : uBytes;
	const uint uRead = pOpen->pFile->Read(this->pBuffer, uBytes);
	if(uRead == FILE_ERROR)
	{
		return this->FileError(pIn, "Could not read", pOpen->sTarget);
	}
	Packet Out(MSG_OK);
	Out.PutBlock(this->pBuffer, uRead);
	return this->Send(pIn, &Out);
}

bool FileSession::OnOpenWrite(Packet *pIn)
{
	char sPath[FILESERV_PATH_SIZE];
	if(!this->GetPath(pIn, sPath) || strlen(sPath) <= 3)
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_OPEN_WRITE needs a complete path.");
	}
	const bool bReplace = pIn->GetBool();
	uint uSlot = 0;
	while(uSlot < FILESERV_MAX_FILES && this->Files[uSlot].pFile)
	{
		uSlot++;
	}
	if(uSlot == FILESERV_MAX_FILES)
	{
		return this->Error(pIn, FSERROR_TOO_MANY_FILES, "Too many files are open.");
	}
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sPath, &Info))
	{
		if(Info.uAttributes & FILEATTRIB_DIRECTORY)
		{
			return this->Error(pIn, SFSERROR_IS_DIRECTORY, "There is a directory with that name.");
		}
		if(!bReplace)
		{
			return this->Error(pIn, SFSERROR_EXISTS, "The file exists already.");
		}
	}

	//It is written next to where it goes, and only becomes that file when all of it came: see OnClose().
	OPENFILE *pOpen = &this->Files[uSlot];
	memset(pOpen, 0, sizeof(OPENFILE));
	strcpy(pOpen->sTarget, sPath);
	char sDirectory[FILESERV_PATH_SIZE];
	strcpy(sDirectory, sPath);
	const int iSlash = LastIndexOf(sDirectory, '\\');
	sDirectory[(iSlash > 2) ? iSlash : 3] = '\0';
	char sName[32];
	snprintf(sName, sizeof(sName), "~FILESERV%u-%u.TMP", this->Number(), uSlot + 1);
	JoinPath(pOpen->sTemp, sDirectory, sName);

	File *pFile = new File();
	if(!pFile->Open(pOpen->sTemp, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		delete pFile;
		return this->FileError(pIn, "Could not write in", sDirectory);
	}
	pOpen->pFile = pFile;
	pOpen->bWrite = true;
	pOpen->bReplace = bReplace;

	char sText[FILESERV_PATH_SIZE + 32];
	snprintf(sText, sizeof(sText), "receiving %s", sPath);
	this->Log(sText);

	Packet Out(MSG_OK);
	Out.PutUInt(uSlot + 1);
	return this->Send(pIn, &Out);
}

bool FileSession::OnWrite(Packet *pIn)
{
	OPENFILE *pOpen = this->GetFile(pIn);
	uint uBytes;
	const byte *pData = pIn->GetBlock(&uBytes);
	if(!pOpen || !pOpen->bWrite || !pData)
	{
		return this->Error(pIn, FSERROR_BAD_HANDLE, "No file is open for writing with that handle.");
	}
	if(uBytes && pOpen->pFile->Write(pData, uBytes) != uBytes)
	{
		const uint uError = FileSystem::LastError();
		char sText[FILESERV_PATH_SIZE + 128];
		snprintf(sText, sizeof(sText), "Could not write %s: %s", pOpen->sTarget, FileSystem::LastErrorText());
		this->CloseFile(pOpen, false);
		return this->Error(pIn, uError, sText);
	}
	return this->Ok(pIn);
}

bool FileSession::OnClose(Packet *pIn)
{
	OPENFILE *pOpen = this->GetFile(pIn);
	const bool bKeep = pIn->GetBool();
	if(!pOpen)
	{
		return this->Error(pIn, FSERROR_BAD_HANDLE, "No file is open with that handle.");
	}
	if(!pOpen->bWrite || !bKeep)
	{
		this->CloseFile(pOpen, false);
		return this->Ok(pIn);
	}

	//The new file takes the place of the old one.
	char sTarget[FILESERV_PATH_SIZE];
	strcpy(sTarget, pOpen->sTarget);
	char sTemp[FILESERV_PATH_SIZE];
	strcpy(sTemp, pOpen->sTemp);
	const bool bReplace = pOpen->bReplace;
	this->CloseFile(pOpen, true);
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sTarget, &Info))
	{
		if(!bReplace || (Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			FileSystem::DeleteFile(sTemp);
			return this->Error(pIn, SFSERROR_EXISTS, "Something with that name came meanwhile.");
		}
		if(!FileSystem::DeleteFile(sTarget))
		{
			const uint uError = FileSystem::LastError();
			char sText[FILESERV_PATH_SIZE + 128];
			snprintf(sText, sizeof(sText), "Could not replace %s: %s", sTarget, FileSystem::LastErrorText());
			FileSystem::DeleteFile(sTemp);
			return this->Error(pIn, uError, sText);
		}
	}
	if(!FileSystem::Rename(sTemp, sTarget))
	{
		const uint uError = FileSystem::LastError();
		char sText[FILESERV_PATH_SIZE + 128];
		snprintf(sText, sizeof(sText), "Could not name %s: %s", sTarget, FileSystem::LastErrorText());
		FileSystem::DeleteFile(sTemp);
		return this->Error(pIn, uError, sText);
	}
	char sText[FILESERV_PATH_SIZE + 32];
	snprintf(sText, sizeof(sText), "received %s", sTarget);
	this->Log(sText);
	return this->Ok(pIn);
}

bool FileSession::OnHash(Packet *pIn)
{
	char sPath[FILESERV_PATH_SIZE];
	if(!this->GetPath(pIn, sPath))
	{
		return this->Error(pIn, FSERROR_BAD_REQUEST, "MSG_HASH needs a complete path.");
	}
	File Source;
	if(!Source.Open(sPath, FILE_READ))
	{
		return this->FileError(pIn, "Could not open", sPath);
	}
	SHA1_CTX Context;
	SHA1Init(&Context);
	for(;;)
	{
		const uint uRead = Source.Read(this->pBuffer, FILESERV_MAX_READ);
		if(uRead == FILE_ERROR)
		{
			return this->FileError(pIn, "Could not read", sPath);
		}
		if(uRead == 0)
		{
			break;
		}
		SHA1Update(&Context, this->pBuffer, uRead);
	}
	byte Digest[20];
	SHA1Final(Digest, &Context);
	Packet Out(MSG_OK);
	Out.PutBytes(Digest, 20);
	return this->Send(pIn, &Out);
}

bool FileSession::OnSystem(Packet *pIn)
{
	SYSNETINFO Net;
	char sIp[IP_TEXT_SIZE] = "";
	if(Network::GetInfo(&Net))
	{
		Network::FormatIp(Net.uIp, sIp);
	}
	SYSMEMORYINFO Memory;
	GetMemoryInfo(&Memory);
	Packet Out(MSG_OK);
	Out.PutUInt(SYSCALL_VERSION);
	Out.PutString(sIp);
	Out.PutUInt(GetCpuCount());
	Out.PutUInt64((ui64)Memory.uPageCount * Memory.uPageSize);
	Out.PutUInt64((ui64)Memory.uUsedPages * Memory.uPageSize);
	Out.PutUInt(GetTickCount());
	Out.PutUInt(this->pOwner->ClientCount());
	return this->Send(pIn, &Out);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
