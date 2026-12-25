////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPDEVICES_CPP_
#define _RDPSERV_RDPDEVICES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpDevices.h. The names in quotes are those of the document MS-RDPEFS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "RdpDevices.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Messages, with "RDPDR_CTYP_CORE" in the low half.
#define DEVICES_HELLO		0x496E4472		//"PAKID_CORE_SERVER_ANNOUNCE"
#define DEVICES_CLIENT_ID	0x43434472		//"PAKID_CORE_CLIENTID_CONFIRM", from both sides.
#define DEVICES_NAME		0x434E4472
#define DEVICES_SERVER_CAN	0x53504472
#define DEVICES_CLIENT_CAN	0x43504472
#define DEVICES_LIST		0x44414472
#define DEVICES_REMOVED		0x444D4472
#define DEVICES_REPLY		0x64724472
#define DEVICES_LOGGED_IN	0x554C4472		//"PAKID_CORE_USER_LOGGEDON"
#define DEVICES_ANSWER		0x49434472		//"PAKID_CORE_DEVICE_IOCOMPLETION"

#define VERSION_MAJOR		1
#define VERSION_MINOR		13
#define CAN_GENERAL			1
#define CAN_DRIVES			4
#define GENERAL_REMOVE		0x0001			//"RDPDR_DEVICE_REMOVE_PDUS"
#define GENERAL_LOGGED_IN	0x0004			//"RDPDR_USER_LOGGEDON_PDU"
#define DEVICE_DRIVE		8				//"RDPDR_DTYP_FILESYSTEM"
#define STATUS_NOT_SUPPORTED	0xC00000BB

#define DOS_NAME			8				//Bytes
#define FIRST_DRIVE_LETTER	'M'				//Of the drive C of the client, if it is free. D is N, and so on.
#define MAX_MESSAGE			(256 * 1024)	//From the client. The longest are answers with data that was read.
#define BUSY_TIME			200				//Milliseconds. Applications often want something else right after an answer.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpDevices::RdpDevices(RdpTransport *pTransport) : Channel(pTransport, MAX_MESSAGE)
{
	this->sClient = "";
	this->pZone = NULL;
	this->uDrives = 0;
	this->uNew = 0;
	this->pData = NULL;
	this->uBusyAt = 0;
	this->bWasBusy = false;
	this->sNews[0] = '\0';
}

RdpDevices::~RdpDevices(void)
{
	this->Stop();
	free(this->pData);
}

void RdpDevices::Stop(void)
{
	while(this->uDrives)
	{
		delete this->pDrives[--this->uDrives];
	}
	this->uNew = 0;
}

bool RdpDevices::Start(uint uChannel, bool bShow, const char *sNewClient, const RDPTIMEZONE *pNewZone)
{
	this->sClient = sNewClient;
	this->pZone = pNewZone;
	this->pData = (byte *)malloc(DRIVE_MAX_DATA);
	if(!this->pData || !this->Channel.Open(uChannel, bShow))
	{
		return false;
	}
	this->SendNumber(DEVICES_HELLO, VERSION_MAJOR | (VERSION_MINOR << 16), 1);
	return true;
}

const char *RdpDevices::News(void) const
{
	return this->sNews[0] ? this->sNews : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Several messages are only two numbers.
void RdpDevices::SendNumber(uint uMessage, uint uFirst, uint uSecond)
{
	byte Message[12];
	RdpWriter Writer(Message, sizeof(Message));
	Writer.Dword(uMessage);
	Writer.Dword(uFirst);
	Writer.Dword(uSecond);
	(void)this->Channel.Add(&Writer);
}

void RdpDevices::SendCapabilities(void)
{
	byte Message[64];
	RdpWriter Writer(Message, sizeof(Message));
	Writer.Dword(DEVICES_SERVER_CAN);
	Writer.Word(2);
	Writer.Word(0);

	Writer.Word(CAN_GENERAL);
	Writer.Word(44);
	Writer.Dword(2);			//The version of this part.
	Writer.Dword(0);			//The kind of system, which nobody looks at.
	Writer.Dword(0);
	Writer.Word(VERSION_MAJOR);
	Writer.Word(VERSION_MINOR);
	Writer.Dword(0xFFFF);		//Every kind of request.
	Writer.Dword(0);
	Writer.Dword(GENERAL_REMOVE | GENERAL_LOGGED_IN);
	Writer.Dword(0);
	Writer.Dword(0);
	Writer.Dword(0);

	Writer.Word(CAN_DRIVES);
	Writer.Word(8);
	Writer.Dword(2);
	(void)this->Channel.Add(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpDevices::Receive(RdpReader *pIn)
{
	RdpReader Message;
	if(!this->Channel.Receive(pIn, &Message))
	{
		return;
	}
	switch(Message.Dword())
	{
		case DEVICES_CLIENT_ID:
			break;
		case DEVICES_NAME:		//The last one before this server says what it can do.
			this->SendCapabilities();
			this->SendNumber(DEVICES_CLIENT_ID, VERSION_MAJOR | (VERSION_MINOR << 16), 1);
			break;
		case DEVICES_CLIENT_CAN:
			this->ReadCapabilities(&Message);
			break;
		case DEVICES_LIST:
			this->ReadDevices(&Message);
			break;
		case DEVICES_REMOVED:
			this->RemoveDevices(&Message);
			break;
		case DEVICES_ANSWER:
			this->HandleAnswer(&Message);
			break;
	}
}

//The client waits with its drives until somebody has logged in. That was before this channel started.
void RdpDevices::ReadCapabilities(RdpReader *pIn)
{
	const uint uSets = pIn->Word();
	pIn->Skip(2);
	bool bWaits = false;
	for(uint uSet = 0; uSet < uSets && pIn->Left() >= 4; uSet++)
	{
		const uint uKind = pIn->Word();
		const uint uLength = pIn->Word();
		RdpReader Set = pIn->Part((uLength > 4) ? uLength - 4 : 0);
		if(uKind == CAN_GENERAL)
		{
			Set.Skip(24);
			bWaits = (Set.Dword() & GENERAL_LOGGED_IN) != 0;
		}
	}
	if(bWaits)
	{
		byte Message[4];
		RdpWriter Writer(Message, sizeof(Message));
		Writer.Dword(DEVICES_LOGGED_IN);
		(void)this->Channel.Add(&Writer);
	}
}

void RdpDevices::ReadDevices(RdpReader *pIn)
{
	const uint uCount = pIn->Dword();
	for(uint uNumber = 0; uNumber < uCount && !pIn->Failed(); uNumber++)
	{
		const uint uKind = pIn->Dword();
		const uint uDevice = pIn->Dword();
		const byte *pName = pIn->Bytes(DOS_NAME);
		pIn->Skip(pIn->Dword());	//A longer name, and what the drive can do.
		if(pIn->Failed())
		{
			return;
		}
		const bool bTake = uKind == DEVICE_DRIVE && this->uNew + this->uDrives < MAX_CLIENT_DRIVES;
		if(bTake)
		{
			this->RemoveDrive(uDevice);
			NEWDRIVE *pNew = &this->New[this->uNew++];
			pNew->uDevice = uDevice;
			uint uLength = 0;
			for(; uLength < DOS_NAME && pName[uLength] >= ' ' && pName[uLength] < 127; uLength++)
			{
				pNew->sName[uLength] = (char)pName[uLength];
			}
			pNew->sName[uLength] = '\0';
		}
		this->SendNumber(DEVICES_REPLY, uDevice, bTake ? 0 : STATUS_NOT_SUPPORTED);
	}
}

void RdpDevices::RemoveDevices(RdpReader *pIn)
{
	const uint uCount = pIn->Dword();
	for(uint uNumber = 0; uNumber < uCount && !pIn->Failed(); uNumber++)
	{
		this->RemoveDrive(pIn->Dword());
	}
}

void RdpDevices::HandleAnswer(RdpReader *pIn)
{
	const uint uDevice = pIn->Dword();
	const uint uNumber = pIn->Dword();
	const uint uStatus = pIn->Dword();
	for(uint uDrive = 0; uDrive < this->uDrives && !pIn->Failed(); uDrive++)
	{
		if(this->pDrives[uDrive]->Device() == uDevice)
		{
			this->pDrives[uDrive]->Complete(uNumber, uStatus, pIn);
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"C:" becomes "C on" and the name of the client.
void RdpDevices::CreateDrive(const NEWDRIVE *pNew)
{
	char sName[DISK_NAME_SIZE];
	const char cLetter = ToUpper(pNew->sName[0]);
	const bool bIsLetter = cLetter >= 'A' && cLetter <= 'Z' && (pNew->sName[1] == ':' || !pNew->sName[1]);
	if(bIsLetter)
	{
		snprintf(sName, sizeof(sName), "%c on %s", cLetter, this->sClient);
	}
	else{
		snprintf(sName, sizeof(sName), "%s on %s", pNew->sName, this->sClient);
	}
	const char cWanted = (bIsLetter && cLetter >= 'C') ? FIRST_DRIVE_LETTER + cLetter - 'C' : 0;
	RdpDrive *pDrive = new RdpDrive(&this->Channel, this->pZone, pNew->uDevice);
	if(!pDrive || !pDrive->Create(sName, (cWanted <= 'Z') ? cWanted : 0))
	{
		snprintf(this->sNews, sizeof(this->sNews), "drive %s could not get a letter", sName);
		delete pDrive;
		return;
	}
	this->pDrives[this->uDrives++] = pDrive;
	snprintf(this->sNews, sizeof(this->sNews), "drive %s is %c:", sName, pDrive->Letter());
}

void RdpDevices::RemoveDrive(uint uDevice)
{
	for(uint uIndex = 0; uIndex < this->uNew; uIndex++)
	{
		if(this->New[uIndex].uDevice == uDevice)
		{
			this->New[uIndex--] = this->New[--this->uNew];
		}
	}
	for(uint uDrive = 0; uDrive < this->uDrives; uDrive++)
	{
		if(this->pDrives[uDrive]->Device() == uDevice)
		{
			snprintf(this->sNews, sizeof(this->sNews), "drive %c: is not shared any more", this->pDrives[uDrive]->Letter());
			delete this->pDrives[uDrive];
			this->pDrives[uDrive] = this->pDrives[--this->uDrives];
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpDevices::Update(bool bCanCreate)
{
	if(!this->Channel.IsOpen())
	{
		return true;
	}
	this->sNews[0] = '\0';
	if(bCanCreate && this->uNew) //One each time: each has something for the log.
	{
		this->CreateDrive(&this->New[0]);
		this->uNew--;
		memmove(&this->New[0], &this->New[1], this->uNew * sizeof(NEWDRIVE));
	}
	bool bBusy = false;
	for(uint uDrive = 0; uDrive < this->uDrives; uDrive++)
	{
		this->pDrives[uDrive]->Update(this->pData);
		bBusy = bBusy || this->pDrives[uDrive]->IsBusy();
	}
	if(bBusy)
	{
		this->uBusyAt = GetTickCount();
	}
	this->bWasBusy = bBusy || (this->bWasBusy && GetTickCount() - this->uBusyAt < BUSY_TIME);
	return this->Channel.Update();
}

bool RdpDevices::IsBusy(void) const
{
	return this->bWasBusy;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
