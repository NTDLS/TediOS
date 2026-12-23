////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HUB_CPP_
#define _HUB_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    USB hubs. A hub is a device itself: requests to it say what is connected to its ports, and it reports on its interrupt pipe when that changes.

    A hub for USB 3 is two hubs in one, which each find their own devices: one for USB 2 and one for USB 3.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "USB.h"
#include "UsbHost.h"

#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HUB_MAX_PORTS		15		//What fits in a route.
#define HUB_SET_DEPTH		12		//A request of USB 3 hubs.
#define HUB_ERRORS			10		//In a row, after which its reports are given up.
#define HUB_SCAN_TIME		1000	//Milliseconds between two looks at the ports without a report.

//Features of a port, for the requests that set and clear them.
#define PORT_RESET			4
#define PORT_POWER			8
#define PORT_C_CONNECTION	16		//The last one that changed is cleared like this.
#define PORT_C_ENABLE		17
#define PORT_C_SUSPEND		18
#define PORT_C_OVERCURRENT	19
#define PORT_C_RESET		20
#define PORT_C_LINK_STATE	25		//Of USB 3 hubs, and the next two.
#define PORT_C_CONFIG_ERROR	26
#define PORT_WARM_RESET		28
#define PORT_C_WARM_RESET	29

//The status of a port, and in the upper half what has changed.
#define STATUS_CONNECTED	0x0001u
#define STATUS_ENABLED		0x0002u
#define STATUS_RESET		0x0010u
#define STATUS_LOW_SPEED	0x0200u	//Of USB 2 hubs.
#define STATUS_HIGH_SPEED	0x0400u
#define STATUS_LINK			0x01E0u	//Of USB 3 hubs.
#define STATUS_LINK_BROKEN	0x00C0u
#define CHANGE_CONNECTED	0x00010000u
#define CHANGE_ENABLED		0x00020000u
#define CHANGE_SUSPENDED	0x00040000u
#define CHANGE_OVERCURRENT	0x00080000u
#define CHANGE_RESET		0x00100000u
#define CHANGE_WARM_RESET	0x00200000u	//These only of USB 3 hubs.
#define CHANGE_LINK_STATE	0x00400000u
#define CHANGE_CONFIG_ERROR	0x00800000u

typedef struct _tag_Hub {
	USBDEVICE *pDevice;
	USBPORTS Ports;
	USBPIPE Pipe;
	USBTRANSFER Report;
	uint uScannedAt;
	uint uErrors;
	volatile bool bReported;		//The report has ended, and is started again after the ports were looked at.
	struct _tag_Hub *pNext;
} HUB;

#define HUB_PAUSE			20		//Milliseconds between looks, also for a hub that says all the time that something has changed.

static HUB *gHubs;					//Only for the USB thread.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//STATUS_* and CHANGE_*. Returns false if the hub does not answer.
static bool ReadPort(USBDEVICE *pDevice, uint uPort, uint *pStatus)
{
	*pStatus = 0;
	return UsbControl(pDevice, USB_IN | USB_CLASS_PORT, USB_GET_STATUS, 0, uPort, pStatus, 4) == 4;
}

static bool SetPort(USBDEVICE *pDevice, uint uPort, uint uFeature, bool bSet)
{
	return UsbControl(pDevice, USB_CLASS_PORT, bSet ? USB_SET_FEATURE : USB_CLEAR_FEATURE, uFeature, uPort, NULL, 0) >= 0;
}

//A hub reports a change until it is cleared.
static void ClearChanges(USBDEVICE *pDevice, uint uPort, uint uStatus)
{
	const bool bSuper = (pDevice->uSpeed == USB_SUPER);
	static const struct { uint uChange; uint uFeature; bool bSuper; bool bUsb2; } Changes[] = {
		{ CHANGE_CONNECTED, PORT_C_CONNECTION, true, true },
		{ CHANGE_ENABLED, PORT_C_ENABLE, false, true },
		{ CHANGE_SUSPENDED, PORT_C_SUSPEND, false, true },
		{ CHANGE_OVERCURRENT, PORT_C_OVERCURRENT, true, true },
		{ CHANGE_RESET, PORT_C_RESET, true, true },
		{ CHANGE_WARM_RESET, PORT_C_WARM_RESET, true, false },
		{ CHANGE_LINK_STATE, PORT_C_LINK_STATE, true, false },
		{ CHANGE_CONFIG_ERROR, PORT_C_CONFIG_ERROR, true, false }
	};
	for(uint uIndex = 0; uIndex < sizeof(Changes) / sizeof(Changes[0]); uIndex++)
	{
		if((uStatus & Changes[uIndex].uChange) && (bSuper ? Changes[uIndex].bSuper : Changes[uIndex].bUsb2))
		{
			(void)SetPort(pDevice, uPort, Changes[uIndex].uFeature, false);
		}
	}
}

static uint HubPortStatus(USBPORTS *pPorts, uint uPort)
{
	USBDEVICE *pDevice = pPorts->pHub;
	uint uStatus;
	if(!ReadPort(pDevice, uPort, &uStatus))
	{
		return pPorts->Devices[uPort] ? USBPORT_CONNECTED : 0; //As it was. If the hub itself is gone, its own port says that.
	}
	ClearChanges(pDevice, uPort, uStatus);
	return ((uStatus & STATUS_CONNECTED) ? USBPORT_CONNECTED : 0) | ((uStatus & CHANGE_CONNECTED) ? USBPORT_CHANGED : 0);
}

static uint HubResetPort(USBPORTS *pPorts, uint uPort)
{
	USBDEVICE *pDevice = pPorts->pHub;
	const bool bSuper = (pDevice->uSpeed == USB_SUPER);
	uint uStatus;
	(void)ReadPort(pDevice, uPort, &uStatus);
	const bool bWarm = bSuper && (uStatus & STATUS_LINK) == STATUS_LINK_BROKEN;
	if(!SetPort(pDevice, uPort, bWarm ? PORT_WARM_RESET : PORT_RESET, true))
	{
		return 0;
	}
	for(uint uTry = 0; uTry < 50; uTry++)
	{
		Sleep(10);
		if(!ReadPort(pDevice, uPort, &uStatus) || !(uStatus & STATUS_CONNECTED))
		{
			break;
		}
		if(!(uStatus & STATUS_RESET) && (uStatus & (CHANGE_RESET | CHANGE_WARM_RESET)))
		{
			break;
		}
	}
	ClearChanges(pDevice, uPort, uStatus & ~CHANGE_CONNECTED);
	if((uStatus & (STATUS_CONNECTED | STATUS_ENABLED)) != (STATUS_CONNECTED | STATUS_ENABLED))
	{
		return 0;
	}
	return bSuper ? USB_SUPER : (uStatus & STATUS_LOW_SPEED) ? USB_LOW : (uStatus & STATUS_HIGH_SPEED) ? USB_HIGH : USB_FULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The hub has a change, or its report failed. The USB thread does the rest.
static void Reported(USBTRANSFER *pTransfer)
{
	HUB *pHub = (HUB *)pTransfer->pContext;
	if(pTransfer->uStatus != USB_CANCELLED)
	{
		pHub->Ports.bChanged = true;
		pHub->bReported = true;
		USB::Wake();
	}
}

static void Hub_Detach(void *pContext)
{
	HUB *pHub = (HUB *)pContext;
	HUB **ppLink = &gHubs;
	while(*ppLink && *ppLink != pHub)
	{
		ppLink = &(*ppLink)->pNext;
	}
	if(*ppLink)
	{
		*ppLink = pHub->pNext;
	}
	UsbClose(&pHub->Pipe);
	UsbRemoveDevices(&pHub->Ports);
	UsbFreePages(pHub->Report.pData, 1);
	free(pHub);
	Serial->Log("USB: a hub is gone.");
}

bool Hub_Attach(USBDEVICE *pDevice, const USBINTERFACE *pInterface)
{
	const bool bSuper = (pDevice->uSpeed == USB_SUPER);
	byte Descriptor[16];
	memset(Descriptor, 0, sizeof(Descriptor));
	if(pDevice->uDepth >= USB_HUB_DEPTH || UsbControl(pDevice, USB_IN | USB_CLASS_REQUEST, USB_GET_DESCRIPTOR,
		(bSuper ? USB_DESC_SUPER_HUB : USB_DESC_HUB) << 8, 0, Descriptor, bSuper ? 12 : 9) < 7)
	{
		return false;
	}
	HUB *pHub = (HUB *)calloc(sizeof(HUB), 1);
	if(!pHub)
	{
		return false;
	}
	pHub->pDevice = pDevice;
	pHub->Ports.pHost = pDevice->pHost;
	pHub->Ports.pHub = pDevice;
	pHub->Ports.pContext = pHub;
	pHub->Ports.uCount = (Descriptor[2] < HUB_MAX_PORTS) ? Descriptor[2] : HUB_MAX_PORTS;
	pHub->Ports.Status = HubPortStatus;
	pHub->Ports.Reset = HubResetPort;
	pHub->Ports.bChanged = true;
	pDevice->uHubPorts = pHub->Ports.uCount;
	pDevice->uHubDelay = (Descriptor[3] >> 5) & 3;
	if(!pDevice->pHost->pDriver->ChangeDevice(pDevice)
		|| (bSuper && UsbControl(pDevice, USB_CLASS_REQUEST, HUB_SET_DEPTH, pDevice->uDepth, 0, NULL, 0) < 0)
		|| !(pHub->Report.pData = UsbPages(1)) || !UsbAddFunction(pDevice, Hub_Detach, pHub))
	{
		UsbFreePages(pHub->Report.pData, 1);
		free(pHub);
		return false;
	}
	for(uint uPort = 1; uPort <= pHub->Ports.uCount; uPort++)
	{
		(void)SetPort(pDevice, uPort, PORT_POWER, true);
	}
	Sleep(Descriptor[5] * 2 + 20); //What it says that its power needs, in units of 2 milliseconds.

	//Without the reports, the ports are only looked at from time to time.
	if(UsbOpen(&pHub->Pipe, pDevice, &pInterface->InterruptIn))
	{
		pHub->Report.pPipe = &pHub->Pipe;
		pHub->Report.uBytes = pHub->Pipe.uMaxPacket;
		pHub->Report.pDone = Reported;
		pHub->Report.pContext = pHub;
		pHub->bReported = true; //So that Hub_Work() starts it.
	}
	pHub->pNext = gHubs;
	gHubs = pHub;
	Serial->Log("USB: a hub with %u ports, %04x:%04x.", pHub->Ports.uCount, (uint)pDevice->uVendor, (uint)pDevice->uProduct);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Hub_WaitTime(uint uTime)
{
	for(const HUB *pHub = gHubs; pHub; pHub = pHub->pNext)
	{
		if(pHub->Ports.bChanged)
		{
			return HUB_PAUSE;
		}
	}
	return uTime;
}

bool Hub_Work(void)
{
	for(HUB *pHub = gHubs; pHub; pHub = pHub->pNext)
	{
		if(GetTickCount() - pHub->uScannedAt < (pHub->Ports.bChanged ? HUB_PAUSE : HUB_SCAN_TIME))
		{
			continue;
		}
		pHub->Ports.bChanged = false;
		pHub->uScannedAt = GetTickCount();
		if(pHub->bReported && pHub->uErrors < HUB_ERRORS)
		{
			pHub->bReported = false;
			const bool bFailed = pHub->Report.uStatus == USB_STALL || pHub->Report.uStatus == USB_ERROR;
			pHub->uErrors = bFailed ? pHub->uErrors + 1 : 0;
			if(bFailed)
			{
				(void)UsbClearHalt(&pHub->Pipe);
			}
		}
		const bool bAgain = UsbScan(&pHub->Ports); //This can add or remove other hubs, so gHubs is not the same anymore.
		if(pHub->Pipe.pDevice && !pHub->Pipe.pActive && pHub->uErrors < HUB_ERRORS && !pHub->bReported)
		{
			(void)UsbSubmit(&pHub->Report); //Now, else it would report what was just looked at.
		}
		pHub->Ports.bChanged = pHub->Ports.bChanged || bAgain;
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
