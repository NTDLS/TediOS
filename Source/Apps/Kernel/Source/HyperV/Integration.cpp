////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _INTEGRATION_CPP_
#define _INTEGRATION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The small services of Hyper-V that only answer questions: the heartbeat, which says that the system still runs, and the
        shutdown that Hyper-V Manager and Stop-VM ask for.

    All of them use the same messages. The first one agrees on a version. An answer is the message itself, changed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "VMBus.h"

#include "../Core/Power.h"
#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SERVICE_NEGOTIATE			0
#define SERVICE_HEARTBEAT			1
#define SERVICE_SHUTDOWN			3

#define SERVICE_FLAG_TRANSACTION	1
#define SERVICE_FLAG_RESPONSE		4

#define SERVICE_FAILED				0x80004005u

typedef struct _tag_Service_Version {
	ushort uMajor;
	ushort uMinor;
} SERVICEVERSION;

typedef struct _tag_Service_Message {
	uint uPipeFlags;
	uint uPipeBytes;
	SERVICEVERSION Frame;			//Of this header.
	ushort uType;					//SERVICE_*
	SERVICEVERSION Message;			//Of what follows.
	ushort uBytes;
	uint uStatus;
	byte uTransaction;
	byte uFlags;
	ushort uReserved;
} __attribute__((packed)) SERVICEMESSAGE;

typedef struct _tag_Service_Negotiate {
	ushort uFrameVersions;			//How many follow: first these, then uMessageVersions.
	ushort uMessageVersions;
	uint uReserved;
	SERVICEVERSION Versions[2];
} SERVICENEGOTIATE;

typedef struct _tag_Service_Shutdown {
	uint uReason;
	uint uTimeout;					//In seconds.
	uint uAction;					//Bit 0: also if a process does not want to. The rest is SHUTDOWN_*.
} SERVICESHUTDOWN;

#define SHUTDOWN_OFF				0
#define SHUTDOWN_RESTART			1	//The next one is to hibernate, which we can not.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The newest version in the list that is not newer than the one we know.
static SERVICEVERSION ChooseVersion(const SERVICEVERSION *pVersions, uint uCount, ushort uMajor, ushort uMinor)
{
	SERVICEVERSION Best = { 1, 0 };
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		const uint uVersion = ((uint)pVersions[uIndex].uMajor << 16) | pVersions[uIndex].uMinor;
		if(uVersion <= (((uint)uMajor << 16) | uMinor) && uVersion >= (((uint)Best.uMajor << 16) | Best.uMinor))
		{
			Best = pVersions[uIndex];
		}
	}
	return Best;
}

//Does what all services have in common. Returns the data of the message if the service has to do something with it, else
//	NULL. In either case Answer() has to send it back. uMinor is the version 3.x of the service that we know.
static byte *OpenMessage(byte *pData, uint uBytes, ushort uMinor, uint uType, uint uMinBytes)
{
	SERVICEMESSAGE *pMessage = (SERVICEMESSAGE *)pData;
	byte *pBody = pData + sizeof(SERVICEMESSAGE);
	const uint uBodyBytes = uBytes - sizeof(SERVICEMESSAGE);
	if(pMessage->uType == uType && uBodyBytes >= uMinBytes)
	{
		return pBody;
	}

	SERVICENEGOTIATE *pNegotiate = (SERVICENEGOTIATE *)pBody;
	if(pMessage->uType == SERVICE_NEGOTIATE && uBodyBytes >= sizeof(SERVICENEGOTIATE) && uBodyBytes >=
		8 + ((uint)pNegotiate->uFrameVersions + pNegotiate->uMessageVersions) * sizeof(SERVICEVERSION))
	{
		const SERVICEVERSION *pVersions = (const SERVICEVERSION *)(pBody + 8);
		const SERVICEVERSION Frame = ChooseVersion(pVersions, pNegotiate->uFrameVersions, 3, 0);
		const SERVICEVERSION Message = ChooseVersion(pVersions + pNegotiate->uFrameVersions, pNegotiate->uMessageVersions,
			3, uMinor);
		pNegotiate->uFrameVersions = 1;
		pNegotiate->uMessageVersions = 1;
		pNegotiate->Versions[0] = Frame;
		pNegotiate->Versions[1] = Message;
		pMessage->uBytes = sizeof(SERVICENEGOTIATE);
	}
	else{
		pMessage->uStatus = SERVICE_FAILED;
	}
	return NULL;
}

static void Answer(struct _tag_Vmbus_Channel *pChannel, byte *pData, uint uBytes, ui64 uId)
{
	((SERVICEMESSAGE *)pData)->uFlags = SERVICE_FLAG_TRANSACTION | SERVICE_FLAG_RESPONSE;
	if(!VMBus::Send(pChannel, pData, uBytes, uId, false))
	{
		Serial->Log("VMBus: an answer was not sent");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void HeartbeatReceived(struct _tag_Vmbus_Channel *pChannel, byte *pData, uint uBytes, ui64 uId)
{
	if(uBytes < sizeof(SERVICEMESSAGE))
	{
		return;
	}
	ui64 *pSequence = (ui64 *)OpenMessage(pData, uBytes, 0, SERVICE_HEARTBEAT, sizeof(ui64));
	if(pSequence)
	{
		(*pSequence)++;
	}
	Answer(pChannel, pData, uBytes, uId);
}

static void ShutdownReceived(struct _tag_Vmbus_Channel *pChannel, byte *pData, uint uBytes, ui64 uId)
{
	if(uBytes < sizeof(SERVICEMESSAGE))
	{
		return;
	}
	const SERVICESHUTDOWN *pShutdown = (const SERVICESHUTDOWN *)OpenMessage(pData, uBytes, 1, SERVICE_SHUTDOWN,
		sizeof(SERVICESHUTDOWN));
	const uint uAction = pShutdown ? pShutdown->uAction >> 1 : 0;
	const bool bKnown = pShutdown && uAction <= SHUTDOWN_RESTART;
	if(pShutdown)
	{
		((SERVICEMESSAGE *)pData)->uStatus = bKnown ? 0 : SERVICE_FAILED;
	}
	Answer(pChannel, pData, uBytes, uId); //Before it starts.
	if(bKnown)
	{
		Serial->Log("Hyper-V asks to %s", (uAction == SHUTDOWN_RESTART) ? "restart" : "shut down");
		Power::ShutDown(uAction == SHUTDOWN_RESTART);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//57164f39-9115-4e78-ab55-382f3bd5422d
const VMBUSSERVICE gHeartbeatService = { "Heartbeat",
	{ 0x39, 0x4F, 0x16, 0x57, 0x15, 0x91, 0x78, 0x4E, 0xAB, 0x55, 0x38, 0x2F, 0x3B, 0xD5, 0x42, 0x2D },
	false, NULL, HeartbeatReceived, NULL, 0 };

//0e0b6031-5213-4934-818b-38d90ced39db
const VMBUSSERVICE gShutdownService = { "Shutdown",
	{ 0x31, 0x60, 0x0B, 0x0E, 0x13, 0x52, 0x34, 0x49, 0x81, 0x8B, 0x38, 0xD9, 0x0C, 0xED, 0x39, 0xDB },
	false, NULL, ShutdownReceived, NULL, 0 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
