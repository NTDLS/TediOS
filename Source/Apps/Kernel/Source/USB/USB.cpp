////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _USB_CPP_
#define _USB_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The part of USB that is the same for all controllers and devices, see USB.h. It finds the controllers, finds out what is connected to their
        ports, and gives each device to the driver for its class.

    One thread does all of that, one device after the other: a new device answers to address 0, so there may only be one at a time.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "USB.h"
#include "UsbDisks.h"
#include "UsbHost.h"
#include "UsbInput.h"

#include "../Core/IoApic.h"
#include "../Core/IRQ.H"
#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../Core/Smp.h"
#include "../Drivers/SerialPort.h"
#include "../../../../Common/SFSFormat.H"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define USB_STACK_SIZE		16384
#define POOL_PAGES			384		//1.5 MB for what the controllers read and write, taken at the start so that it is below 4 GB.
#define SPIN_TIME			100		//Microseconds before a thread waits.
#define WAIT_SLICE			5		//Milliseconds to wait for an interrupt before the controller is asked again.
#define POLL_TIME			4		//Milliseconds between two looks at a controller that does not interrupt. Keyboards want 8 or 10.
#define RESCUE_TIME			100		//The same for one that does, in case an interrupt gets lost.
#define SILENT_TRANSFERS	20		//That ended without any interrupt, after which the controller is polled.
#define SCAN_TIME			250		//Milliseconds between two looks at the ports. Most controllers also interrupt for them.
#define CONNECT_TIME		100		//Milliseconds until a plug sits still, from the USB specification.
#define PORT_TRIES			3
#define SETTLE_TIME			3000	//Milliseconds in which every device should have appeared after its controller was reset.
#define DISK_WAIT_TIME		10000	//The most that the start waits for a USB disk.

typedef struct _tag_Device_Descriptor {
	byte uLength;
	byte uType;
	ushort uVersion;
	byte uClass;
	byte uSubClass;
	byte uProtocol;
	byte uMaxPacket;				//Of the control pipe.
	ushort uVendor;
	ushort uProduct;
	ushort uRelease;
	byte uVendorText;
	byte uProductText;
	byte uSerialText;
	byte uConfigurations;
} __attribute__((packed)) DEVICEDESCRIPTOR;

typedef struct _tag_Config_Descriptor {
	byte uLength;
	byte uType;
	ushort uTotalLength;			//With everything that follows it.
	byte uInterfaces;
	byte uNumber;
	byte uText;
	byte uAttributes;
	byte uMaxPower;
} __attribute__((packed)) CONFIGDESCRIPTOR;

typedef struct _tag_Interface_Descriptor {
	byte uLength;
	byte uType;
	byte uNumber;
	byte uAlternate;
	byte uEndpoints;
	byte uClass;
	byte uSubClass;
	byte uProtocol;
	byte uText;
} __attribute__((packed)) INTERFACEDESCRIPTOR;

typedef struct _tag_Endpoint_Descriptor {
	byte uLength;
	byte uType;
	byte uEndpoint;
	byte uAttributes;				//The lowest 2 bits are USB_CONTROL, USB_BULK or USB_INTERRUPT.
	ushort uMaxPacket;
	byte uInterval;
} __attribute__((packed)) ENDPOINTDESCRIPTOR;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static HOST gHosts[USB_HOSTS];
static uint gHostCount;
static WAITQUEUE gQueue;			//Of the thread.
static volatile bool gStarted;		//All controllers run.
static volatile uint gStartedAt;
static volatile bool gIdle;			//The thread knows all devices.
static volatile bool gStopped;
static volatile bool gBroken;
static byte *gPool;
static byte gPoolUsed[POOL_PAGES];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

byte *UsbPages(uint uPages)
{
	uint uFirst = 0;
	while(gPool && uFirst + uPages <= POOL_PAGES)
	{
		//Some controllers can not go on into the next 64 KB.
		const uint uAt = DeviceAddress(gPool + uFirst * USB_PAGE) & 0xFFFF;
		if(uPages <= 16 && uAt + uPages * USB_PAGE > 0x10000)
		{
			uFirst++;
			continue;
		}
		uint uFree = 0;
		while(uFree < uPages && !gPoolUsed[uFirst + uFree])
		{
			uFree++;
		}
		if(uFree == uPages)
		{
			byte *pMemory = gPool + uFirst * USB_PAGE;
			memset(gPoolUsed + uFirst, 1, uPages);
			memset(pMemory, 0, uPages * USB_PAGE);
			return pMemory;
		}
		uFirst += uFree + 1;
	}
	Serial->Log("USB: there is no memory left for another device.");
	return NULL;
}

void UsbFreePages(byte *pMemory, uint uPages)
{
	if(pMemory)
	{
		memset(gPoolUsed + (pMemory - gPool) / USB_PAGE, 0, uPages);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool UsbWaitRegister(volatile byte *pRegisters, uint uRegister, uint uMask, uint uValue, uint uTimeout)
{
	const ui64 uStart = GetMicroseconds();
	while((UsbRead(pRegisters, uRegister) & uMask) != uValue)
	{
		const ui64 uPassed = GetMicroseconds() - uStart;
		if(uPassed > (ui64)uTimeout * 1000)
		{
			return (UsbRead(pRegisters, uRegister) & uMask) == uValue; //A virtual machine can stand still in between.
		}
		if(uPassed > 1000 && Scheduler::CanWait())
		{
			Sleep(1);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void UsbFinish(USBTRANSFER *pTransfer, uint uStatus, uint uMoved)
{
	USBPIPE *pPipe = pTransfer->pPipe;
	USBTRANSFER **ppLink = &pPipe->pDevice->pHost->pPending;
	while(*ppLink && *ppLink != pTransfer)
	{
		ppLink = &(*ppLink)->pNext;
	}
	if(*ppLink)
	{
		*ppLink = pTransfer->pNext;
	}
	pPipe->pActive = NULL;
	pTransfer->pNext = NULL;
	pTransfer->uMoved = uMoved;
	AtomicStore(&pTransfer->uStatus, uStatus);
	if(pTransfer->pDone)
	{
		pTransfer->pDone(pTransfer);
	}
	Scheduler::WakeAll(&pPipe->Queue);
}

bool UsbSubmitLocked(USBTRANSFER *pTransfer)
{
	USBPIPE *pPipe = pTransfer->pPipe;
	HOST *pHost = pPipe->pDevice->pHost;
	pTransfer->uMoved = 0;
	pTransfer->uStatus = USB_ERROR;
	if(pPipe->bClosing || pPipe->pActive || pPipe->pDevice->bGone || !pHost->bRunning || pTransfer->uBytes > pHost->uMaxBytes)
	{
		return false;
	}
	pTransfer->uStatus = USB_PENDING;
	pTransfer->pNext = pHost->pPending;
	pHost->pPending = pTransfer;
	pPipe->pActive = pTransfer;
	UsbKeepOrder(); //All of it must be in memory before the controller starts.
	if(!pHost->pDriver->Submit(pTransfer))
	{
		pHost->pPending = pTransfer->pNext;
		pPipe->pActive = NULL;
		pTransfer->uStatus = USB_ERROR;
		return false;
	}
	return true;
}

bool UsbSubmit(USBTRANSFER *pTransfer)
{
	HOST *pHost = pTransfer->pPipe->pDevice->pHost;
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	const bool bResult = UsbSubmitLocked(pTransfer);
	KLock_Release(&pHost->Lock, uFlags);
	return bResult;
}

//Not in an interrupt handler: the drivers wait until the controller has let go of it.
void UsbCancel(USBTRANSFER *pTransfer)
{
	USBPIPE *pPipe = pTransfer->pPipe;
	HOST *pHost = pPipe->pDevice->pHost;
	uint uFlags = KLock_Acquire(&pHost->Lock);
	const bool bPending = (pPipe->pActive == pTransfer);
	const bool bClosing = pPipe->bClosing;
	pPipe->bClosing = true; //It can still end by itself, but pDone must not start it again.
	KLock_Release(&pHost->Lock, uFlags);
	if(bPending)
	{
		pHost->pDriver->Cancel(pTransfer);
	}
	uFlags = KLock_Acquire(&pHost->Lock);
	if(pPipe->pActive == pTransfer)
	{
		UsbFinish(pTransfer, USB_CANCELLED, 0);
	}
	pPipe->bClosing = bClosing;
	KLock_Release(&pHost->Lock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Lets the driver look for transfers that have ended.
static void CheckHost(HOST *pHost)
{
	if(pHost->bRunning)
	{
		const uint uFlags = KLock_Acquire(&pHost->Lock);
		pHost->pDriver->Check(pHost);
		KLock_Release(&pHost->Lock, uFlags);
	}
}

bool UsbWait(HOST *pHost, WAITQUEUE *pQueue, bool (*bDone)(void *pContext), void *pContext, uint uTimeout)
{
	const ui64 uStart = GetMicroseconds();
	bool bWaited = false;
	for(;;)
	{
		const uint uSeen = pQueue->uGeneration;
		uint uFlags = KLock_Acquire(&pHost->Lock);
		const bool bBefore = bDone(pContext);
		if(!bBefore && pHost->bRunning)
		{
			pHost->pDriver->Check(pHost);
		}
		const bool bResult = bBefore || bDone(pContext);
		if(bResult && !bBefore && bWaited && pHost->bInterrupts && !pHost->uInterrupts && ++pHost->uSilent >= SILENT_TRANSFERS)
		{
			pHost->bInterrupts = false;
			Serial->Log("USB: the %s controller never interrupted, polling instead.", pHost->pDriver->sName);
		}
		KLock_Release(&pHost->Lock, uFlags);
		const ui64 uPassed = GetMicroseconds() - uStart;
		if(bResult || uPassed > (ui64)uTimeout * 1000)
		{
			return bResult;
		}
		if(uPassed < SPIN_TIME || !Scheduler::CanWait())
		{
			continue;
		}
		if(pHost->bInterrupts)
		{
			(void)Scheduler::Wait(pQueue, uSeen, WAIT_SLICE, false);
			bWaited = true;
		}
		else{
			Sleep(1);
		}
	}
}

static bool HasEnded(void *pContext)
{
	const USBTRANSFER *pTransfer = (const USBTRANSFER *)pContext;
	return pTransfer->uStatus != USB_PENDING || pTransfer->pPipe->pDevice->bGone;
}

uint UsbRun(USBTRANSFER *pTransfer, uint uTimeout)
{
	HOST *pHost = pTransfer->pPipe->pDevice->pHost;
	if(!UsbSubmit(pTransfer))
	{
		return pTransfer->uStatus;
	}
	(void)UsbWait(pHost, &pTransfer->pPipe->Queue, HasEnded, pTransfer, uTimeout);
	if(AtomicLoad(&pTransfer->uStatus) == USB_PENDING)
	{
		UsbCancel(pTransfer);
	}
	//Another CPU can still be in UsbFinish(), with the lock. The transfer may be gone after this function.
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	const uint uStatus = pTransfer->uStatus;
	KLock_Release(&pHost->Lock, uFlags);
	return uStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int UsbControl(USBDEVICE *pDevice, byte uType, byte uRequest, ushort uValue, ushort uIndex, void *pData, uint uBytes)
{
	const uint uMaxPackets = pDevice->pHost->uMaxPackets;
	if(uMaxPackets && uBytes > (uMaxPackets - 2) * pDevice->Control.uMaxPacket)
	{
		uBytes = (uMaxPackets - 2) * pDevice->Control.uMaxPacket; //The device sends less then, and the rest is not known.
	}
	if(uBytes > USB_PAGE || pDevice->bGone)
	{
		return -1;
	}
	MutexGuard Guard(&pDevice->Lock);
	USBTRANSFER Transfer;
	memset(&Transfer, 0, sizeof(Transfer));
	Transfer.pPipe = &pDevice->Control;
	Transfer.Setup.uType = uType;
	Transfer.Setup.uRequest = uRequest;
	Transfer.Setup.uValue = uValue;
	Transfer.Setup.uIndex = uIndex;
	Transfer.Setup.uLength = uBytes;
	Transfer.pData = pDevice->pBuffer;
	Transfer.uBytes = uBytes;
	if(uBytes && !(uType & USB_IN))
	{
		memcpy(pDevice->pBuffer, pData, uBytes);
	}
	const uint uStatus = UsbRun(&Transfer, USB_TIMEOUT);
	if(uStatus != USB_DONE)
	{
		if(!pDevice->bGone)
		{
			pDevice->pHost->pDriver->ResetPipe(&pDevice->Control);
		}
		return -1;
	}
	const uint uMoved = (Transfer.uMoved < uBytes) ? Transfer.uMoved : uBytes;
	if(uMoved && (uType & USB_IN))
	{
		memcpy(pData, pDevice->pBuffer, uMoved);
	}
	return uMoved;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool UsbOpen(USBPIPE *pPipe, USBDEVICE *pDevice, const USBPIPE *pNumbers)
{
	memset(pPipe, 0, sizeof(USBPIPE));
	pPipe->pDevice = pDevice;
	pPipe->uEndpoint = pNumbers->uEndpoint;
	pPipe->uType = pNumbers->uType;
	pPipe->uInterval = pNumbers->uInterval;
	pPipe->uBurst = pNumbers->uBurst;
	pPipe->uMaxPacket = pNumbers->uMaxPacket;
	if(!pPipe->uMaxPacket || !pDevice->pHost->pDriver->OpenPipe(pPipe))
	{
		pPipe->pDevice = NULL;
		return false;
	}
	return true;
}

void UsbClose(USBPIPE *pPipe)
{
	if(!pPipe->pDevice)
	{
		return; //It was never open.
	}
	HOST *pHost = pPipe->pDevice->pHost;
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	pPipe->bClosing = true;
	USBTRANSFER *pActive = pPipe->pActive;
	KLock_Release(&pHost->Lock, uFlags);
	if(pActive)
	{
		UsbCancel(pActive);
	}
	pHost->pDriver->ClosePipe(pPipe);
	pPipe->pDevice = NULL;
}

bool UsbClearHalt(USBPIPE *pPipe)
{
	USBDEVICE *pDevice = pPipe->pDevice;
	if(!pDevice || pDevice->bGone)
	{
		return false;
	}
	pDevice->pHost->pDriver->ResetPipe(pPipe);
	return UsbControl(pDevice, USB_TO_ENDPOINT, USB_CLEAR_FEATURE, 0, pPipe->uEndpoint, NULL, 0) >= 0;
}

bool UsbAddFunction(USBDEVICE *pDevice, void (*pDetach)(void *pContext), void *pContext)
{
	if(pDevice->uFunctions >= USB_FUNCTIONS)
	{
		return false;
	}
	pDevice->Functions[pDevice->uFunctions].pDetach = pDetach;
	pDevice->Functions[pDevice->uFunctions].pContext = pContext;
	pDevice->uFunctions++;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Marks a device as gone, so that nobody waits for it anymore, and takes it out of the system.
static void RemoveDevice(USBDEVICE *pDevice)
{
	HOST *pHost = pDevice->pHost;
	pDevice->bGone = true;
	for(uint uIndex = pDevice->uFunctions; uIndex > 0; uIndex--)
	{
		USBFUNCTION *pFunction = &pDevice->Functions[uIndex - 1];
		pFunction->pDetach(pFunction->pContext);
	}
	{
		MutexGuard Guard(&pDevice->Lock);
	}
	pHost->pDriver->RemoveDevice(pDevice);
	if(pDevice->uAddress && !pHost->pDriver->bAddresses)
	{
		pHost->uAddresses[pDevice->uAddress / 32] &= ~(1u << (pDevice->uAddress % 32));
	}
	UsbFreePages(pDevice->pBuffer, 1);
	free(pDevice);
}

void UsbRemoveDevices(USBPORTS *pPorts)
{
	for(uint uPort = 1; uPort <= pPorts->uCount; uPort++)
	{
		if(pPorts->Devices[uPort])
		{
			RemoveDevice(pPorts->Devices[uPort]);
			pPorts->Devices[uPort] = NULL;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives the interface to the driver for its class.
static bool AttachInterface(USBDEVICE *pDevice, const USBINTERFACE *pInterface)
{
	if(pDevice->uFunctions >= USB_FUNCTIONS)
	{
		return false;
	}
	switch(pInterface->uClass)
	{
		case USB_CLASS_HID: return UsbInput_Attach(pDevice, pInterface);
		case USB_CLASS_DISK: return UsbDisks_Attach(pDevice, pInterface);
		case USB_CLASS_HUB: return Hub_Attach(pDevice, pInterface);
		default: return false;
	}
}

//Goes through what follows the configuration descriptor. Returns how many interfaces are used. An interface can have alternatives, only the first is used.
static uint AttachInterfaces(USBDEVICE *pDevice, const byte *pConfig, uint uBytes)
{
	uint uUsed = 0;
	USBINTERFACE Interface;
	memset(&Interface, 0, sizeof(Interface));
	bool bInside = false;
	USBPIPE *pLast = NULL;		//The endpoint before, a descriptor after it can say more about it.
	for(uint uAt = 0; uAt + 2 <= uBytes && pConfig[uAt] >= 2 && uAt + pConfig[uAt] <= uBytes; uAt += pConfig[uAt])
	{
		const byte *pEntry = pConfig + uAt;
		if(pEntry[1] == USB_DESC_INTERFACE && pEntry[0] >= sizeof(INTERFACEDESCRIPTOR))
		{
			const INTERFACEDESCRIPTOR *pNew = (const INTERFACEDESCRIPTOR *)pEntry;
			if(bInside)
			{
				uUsed += AttachInterface(pDevice, &Interface) ? 1 : 0;
			}
			memset(&Interface, 0, sizeof(Interface));
			pLast = NULL;
			bInside = (pNew->uAlternate == 0);
			Interface.uNumber = pNew->uNumber;
			Interface.uClass = pNew->uClass;
			Interface.uSubClass = pNew->uSubClass;
			Interface.uProtocol = pNew->uProtocol;
		}
		else if(pEntry[1] == USB_DESC_ENDPOINT && pEntry[0] >= sizeof(ENDPOINTDESCRIPTOR) && bInside)
		{
			const ENDPOINTDESCRIPTOR *pNew = (const ENDPOINTDESCRIPTOR *)pEntry;
			const uint uType = pNew->uAttributes & 3;
			const bool bIn = (pNew->uEndpoint & USB_IN) != 0;
			pLast = (uType == USB_BULK) ? (bIn ? &Interface.BulkIn : &Interface.BulkOut) : (uType == USB_INTERRUPT && bIn) ? &Interface.InterruptIn : NULL;
			if(pLast && !pLast->uMaxPacket)
			{
				pLast->uEndpoint = pNew->uEndpoint;
				pLast->uType = uType;
				pLast->uMaxPacket = pNew->uMaxPacket & 0x7FF;
				pLast->uInterval = pNew->uInterval;
			}
			else{
				pLast = NULL; //The first of each kind is enough.
			}
		}
		else if(pEntry[1] == USB_DESC_COMPANION && pEntry[0] >= 6 && pLast)
		{
			pLast->uBurst = (pEntry[2] < 16) ? pEntry[2] : 15;
		}
		else if(pEntry[1] == USB_DESC_HID && pEntry[0] >= 9 && pEntry[6] == USB_DESC_REPORT && bInside)
		{
			Interface.uReportBytes = pEntry[7] | ((uint)pEntry[8] << 8);
		}
	}
	if(bInside)
	{
		uUsed += AttachInterface(pDevice, &Interface) ? 1 : 0;
	}
	return uUsed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives the device an address that no other on this host has.
static bool SetAddress(USBDEVICE *pDevice)
{
	HOST *pHost = pDevice->pHost;
	uint uAddress = 1;
	while(uAddress < 128 && (pHost->uAddresses[uAddress / 32] & (1u << (uAddress % 32))))
	{
		uAddress++;
	}
	if(uAddress == 128 || UsbControl(pDevice, USB_TO_DEVICE, USB_SET_ADDRESS, uAddress, 0, NULL, 0) < 0)
	{
		return false;
	}
	Sleep(10); //It needs 2 to change it.
	pHost->uAddresses[uAddress / 32] |= 1u << (uAddress % 32);
	pDevice->uAddress = uAddress;
	return pHost->pDriver->ChangeDevice(pDevice);
}

//Asks the device what it is, and starts it. Returns false if it does not answer as it should.
static bool StartDevice(USBDEVICE *pDevice)
{
	HOST *pHost = pDevice->pHost;
	if(!pHost->pDriver->bAddresses && !SetAddress(pDevice))
	{
		return false;
	}

	//Only the first 8 bytes at first: they say how large the packets are.
	DEVICEDESCRIPTOR Device;
	memset(&Device, 0, sizeof(Device));
	if(UsbControl(pDevice, USB_IN, USB_GET_DESCRIPTOR, USB_DESC_DEVICE << 8, 0, &Device, 8) < 8 || Device.uType != USB_DESC_DEVICE)
	{
		return false;
	}
	const uint uMaxPacket = (pDevice->uSpeed == USB_SUPER) ? 512 : Device.uMaxPacket;
	if(pDevice->uSpeed != USB_SUPER && uMaxPacket != 8 && uMaxPacket != 16 && uMaxPacket != 32 && uMaxPacket != 64)
	{
		return false;
	}
	if(uMaxPacket != pDevice->Control.uMaxPacket)
	{
		pDevice->Control.uMaxPacket = uMaxPacket;
		if(!pHost->pDriver->ChangeDevice(pDevice))
		{
			return false;
		}
	}
	if(UsbControl(pDevice, USB_IN, USB_GET_DESCRIPTOR, USB_DESC_DEVICE << 8, 0, &Device, sizeof(Device)) < (int)sizeof(Device))
	{
		return false;
	}
	pDevice->uVendor = Device.uVendor;
	pDevice->uProduct = Device.uProduct;
	pDevice->uSerialText = Device.uSerialText;

	CONFIGDESCRIPTOR Config;
	memset(&Config, 0, sizeof(Config));
	if(UsbControl(pDevice, USB_IN, USB_GET_DESCRIPTOR, USB_DESC_CONFIG << 8, 0, &Config, sizeof(Config)) < (int)sizeof(Config)
		|| Config.uType != USB_DESC_CONFIG || Config.uTotalLength < sizeof(Config))
	{
		return false;
	}
	const uint uBytes = (Config.uTotalLength < USB_PAGE) ? Config.uTotalLength : USB_PAGE;
	byte *pConfig = (byte *)calloc(uBytes, 1);
	if(!pConfig)
	{
		return false;
	}
	const int iMoved = UsbControl(pDevice, USB_IN, USB_GET_DESCRIPTOR, USB_DESC_CONFIG << 8, 0, pConfig, uBytes);
	const bool bResult = iMoved >= (int)sizeof(Config) && UsbControl(pDevice, USB_TO_DEVICE, USB_SET_CONFIG, Config.uNumber, 0, NULL, 0) >= 0;
	const uint uUsed = bResult ? AttachInterfaces(pDevice, pConfig, iMoved) : 0;
	free(pConfig);
	if(bResult && !uUsed)
	{
		Serial->Log("USB: there is no driver for device %04x:%04x.", (uint)pDevice->uVendor, (uint)pDevice->uProduct);
	}
	return bResult;
}

//Makes a device known that a port has just reset. Returns NULL if it does not work.
static USBDEVICE *AddDevice(USBPORTS *pPorts, uint uPort, uint uSpeed)
{
	HOST *pHost = pPorts->pHost;
	USBDEVICE *pHub = pPorts->pHub;
	USBDEVICE *pDevice = (USBDEVICE *)calloc(sizeof(USBDEVICE), 1);
	if(!pDevice || !(pDevice->pBuffer = UsbPages(1)))
	{
		if(pDevice)
		{
			free(pDevice);
		}
		return NULL;
	}
	pDevice->pHost = pHost;
	pDevice->pHub = pHub;
	pDevice->uPort = uPort;
	pDevice->uSpeed = uSpeed;
	pDevice->uRootPort = pHub ? pHub->uRootPort : uPort;
	pDevice->uDepth = pHub ? pHub->uDepth + 1 : 0;
	pDevice->uRoute = pHub ? pHub->uRoute | (((uPort < 15) ? uPort : 15) << (pHub->uDepth * 4)) : 0;
	if(pHub && (uSpeed == USB_LOW || uSpeed == USB_FULL))
	{
		pDevice->pTranslator = (pHub->uSpeed == USB_HIGH) ? pHub : pHub->pTranslator;
		pDevice->uTranslatorPort = (pHub->uSpeed == USB_HIGH) ? uPort : pHub->uTranslatorPort;
	}
	pDevice->Control.pDevice = pDevice;
	pDevice->Control.uType = USB_CONTROL;
	pDevice->Control.uMaxPacket = (uSpeed == USB_SUPER) ? 512 : (uSpeed == USB_LOW) ? 8 : 64; //A full speed device can have less: the first 8 bytes that it sends say so.

	if(!pHost->pDriver->AddDevice(pDevice))
	{
		UsbFreePages(pDevice->pBuffer, 1);
		free(pDevice);
		return NULL;
	}
	if(!StartDevice(pDevice))
	{
		RemoveDevice(pDevice);
		return NULL;
	}
	return pDevice;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool UsbScan(USBPORTS *pPorts)
{
	bool bNew = false;
	for(uint uPort = 1; uPort <= pPorts->uCount; uPort++)
	{
		const uint uStatus = pPorts->Status(pPorts, uPort);
		if(pPorts->Devices[uPort] && uStatus != USBPORT_CONNECTED)
		{
			RemoveDevice(pPorts->Devices[uPort]);
			pPorts->Devices[uPort] = NULL;
		}
		if(uStatus != USBPORT_CONNECTED)
		{
			pPorts->uTries[uPort] = 0;
		}
		bNew = bNew || ((uStatus & USBPORT_CONNECTED) && !pPorts->Devices[uPort] && pPorts->uTries[uPort] < PORT_TRIES);
	}
	if(!bNew)
	{
		return false;
	}

	Sleep(CONNECT_TIME); //Once for all of them.
	bool bAgain = false;
	for(uint uPort = 1; uPort <= pPorts->uCount && !gStopped; uPort++)
	{
		const uint uStatus = pPorts->Status(pPorts, uPort);
		if((uStatus & USBPORT_CHANGED) && uStatus != USBPORT_CHANGED)
		{
			bAgain = true; //It did not sit still.
			continue;
		}
		if(!(uStatus & USBPORT_CONNECTED) || pPorts->Devices[uPort] || pPorts->uTries[uPort] >= PORT_TRIES)
		{
			continue;
		}
		pPorts->uTries[uPort]++;
		const uint uSpeed = pPorts->Reset(pPorts, uPort);
		if(!uSpeed)
		{
			bAgain = true;
			continue;
		}
		Sleep(10); //The device may need that after its reset.
		pPorts->Devices[uPort] = AddDevice(pPorts, uPort, uSpeed);
		if(!pPorts->Devices[uPort])
		{
			bAgain = true;
			if(pPorts->uTries[uPort] == PORT_TRIES)
			{
				gBroken = true;
				Serial->Log("USB: the device on port %u of %s does not answer as it should.", uPort, pPorts->pHub ? "a hub" : pPorts->pHost->pDriver->sName);
			}
		}
	}
	return bAgain;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Of a host itself, not of a hub.
static uint HostPortStatus(USBPORTS *pPorts, uint uPort)
{
	return pPorts->pHost->bRunning ? pPorts->pHost->pDriver->PortStatus(pPorts, uPort) : 0;
}

static uint HostResetPort(USBPORTS *pPorts, uint uPort)
{
	return pPorts->pHost->bRunning ? pPorts->pHost->pDriver->ResetPort(pPorts, uPort) : 0;
}

//Once it runs, and its interrupts have a way to a CPU. That can come in any order.
static void EnableInterrupts(HOST *pHost)
{
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	if(pHost->bRunning && pHost->bRouted && !pHost->bInterrupts)
	{
		pHost->bInterrupts = true;
		pHost->pDriver->EnableInterrupts(pHost);
	}
	KLock_Release(&pHost->Lock, uFlags);
}

static void StartHost(HOST *pHost)
{
	PCI::PowerOn(&pHost->Pci);
	PCI::Enable(&pHost->Pci, (pHost->pRegisters ? PCI_COMMAND_MEMORY : PCI_COMMAND_IO) | PCI_COMMAND_BUSMASTER);
	if(!pHost->pDriver->Start(pHost))
	{
		Serial->Log("USB: the %s controller %04x:%04x can not be started.", pHost->pDriver->sName, (uint)pHost->Pci.uVendor, (uint)pHost->Pci.uDeviceId);
		gBroken = true;
		return;
	}
	if(pHost->uPorts > USB_MAX_PORTS)
	{
		pHost->uPorts = USB_MAX_PORTS;
	}
	pHost->Ports.pHost = pHost;
	pHost->Ports.uCount = pHost->uPorts;
	pHost->Ports.Status = HostPortStatus;
	pHost->Ports.Reset = HostResetPort;
	pHost->bRunning = true;
	Serial->Log("USB: %s controller %04x:%04x with %u ports.", pHost->pDriver->sName, (uint)pHost->Pci.uVendor, (uint)pHost->Pci.uDeviceId, pHost->uPorts);
	EnableInterrupts(pHost);
}

//The thread for everything that takes long.
static void UsbThread(void *pArgument)
{
	(void)pArgument;
	(void)Bkl::ReleaseAll(); //HOST::Lock is enough.
	for(uint uHost = 0; uHost < gHostCount; uHost++)
	{
		StartHost(&gHosts[uHost]);
		gHosts[uHost].bStarted = true;
	}
	gStartedAt = GetTickCount();
	gStarted = true;

	uint uScanned = GetTickCount() - SCAN_TIME;
	while(!gStopped)
	{
		const uint uSeen = gQueue.uGeneration;
		const bool bScan = (GetTickCount() - uScanned >= SCAN_TIME);
		bool bMore = false;
		for(uint uHost = 0; uHost < gHostCount; uHost++)
		{
			USBPORTS *pPorts = &gHosts[uHost].Ports;
			if(gHosts[uHost].bRunning && (bScan || pPorts->bChanged))
			{
				pPorts->bChanged = false;
				bMore = UsbScan(pPorts) || bMore;
			}
		}
		if(bScan)
		{
			uScanned = GetTickCount();
		}
		bMore = Hub_Work() || bMore;
		UsbInput::Work();
		bMore = bMore || UsbDisks::Work(); //The last: a disk can take seconds to start, and nobody should wait for the keyboard that long.
		if(!bMore)
		{
			gIdle = (gQueue.uGeneration == uSeen);
			(void)Scheduler::Wait(&gQueue, uSeen, Hub_WaitTime(SCAN_TIME), false);
			gIdle = false;
		}
	}
	for(;;)
	{
		(void)Scheduler::Sleep(1000, false);
	}
}

//Asks the controllers that do not interrupt, and seldom those that do.
static void PollThread(void *pArgument)
{
	(void)pArgument;
	(void)Bkl::ReleaseAll();
	uint uRescued = GetTickCount();
	for(;;)
	{
		const bool bRescue = (GetTickCount() - uRescued >= RESCUE_TIME);
		bool bPolled = false;
		for(uint uHost = 0; uHost < gHostCount; uHost++)
		{
			const bool bPoll = !gHosts[uHost].bInterrupts || IRQ_HasGivenUp(gHosts[uHost].uIrq);
			if(bPoll || bRescue)
			{
				CheckHost(&gHosts[uHost]);
			}
			bPolled = bPolled || bPoll;
		}
		if(bRescue)
		{
			uRescued = GetTickCount();
		}
		(void)Scheduler::Sleep(bPolled ? POLL_TIME : RESCUE_TIME, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Host_Kind {
	const USBHOSTDRIVER *pDriver;
	byte uInterface;				//The programming interface of the PCI device.
	uint uRegisterBytes;			//0 for I/O ports.
} HOSTKIND;

//In the order in which they are started: an EHCI controller gives slow devices to the OHCI or UHCI ones next to it, and some xHCI ones take ports from EHCI.
static const HOSTKIND gKinds[] = {
	{ &gXhciDriver, 0x30, 0x10000 },
	{ &gEhciDriver, 0x20, 0x1000 },
	{ &gOhciDriver, 0x10, 0x1000 },
	{ &gUhciDriver, 0x00, 0 }
};

//Makes the registers of the controller available. The tables for that are only made before the first process.
static bool PrepareHost(HOST *pHost, const HOSTKIND *pKind, const PCIDEVICE *pPci)
{
	memset(pHost, 0, sizeof(HOST));
	pHost->pDriver = pKind->pDriver;
	pHost->Pci = *pPci;
	if(!pKind->uRegisterBytes)
	{
		pHost->uIoBase = PCI::IOBase(pPci);
		return pHost->uIoBase != 0;
	}
	const uintptr_t uAddress = PCI::MemoryBase(pPci);
	if(!uAddress)
	{
		return false; //The BIOS did not give it one.
	}
	for(uint uOffset = 0; uOffset < pKind->uRegisterBytes; uOffset += MEMORY_PAGE_SIZE)
	{
		if(!Paging_MapRegisters((uAddress & ~(uintptr_t)(MEMORY_PAGE_SIZE - 1)) + uOffset))
		{
			return false;
		}
	}
	pHost->pRegisters = (volatile byte *)RegistersToPointer(uAddress);
	pHost->uRegisterBytes = pKind->uRegisterBytes;
	return true;
}

void USB::Initialize(BootStatusMsg bootStatusMsg)
{
	char sText[96];
	for(uint uKind = 0; uKind < sizeof(gKinds) / sizeof(gKinds[0]); uKind++)
	{
		uint uFound = 0;
		PCIDEVICE Pci;
		for(uint uIndex = 0; gHostCount < USB_HOSTS && PCI::FindClass(0x0C, 0x03, &Pci, uIndex); uIndex++)
		{
			HOST *pHost = &gHosts[gHostCount];
			if(PCI::Interface(&Pci) != gKinds[uKind].uInterface)
			{
				continue;
			}
			if(!PrepareHost(pHost, &gKinds[uKind], &Pci))
			{
				Serial->Log("USB: the registers of the %s controller %04x:%04x can not be used.", gKinds[uKind].pDriver->sName, (uint)Pci.uVendor, (uint)Pci.uDeviceId);
				continue;
			}
			KLock_Init(&pHost->Lock, gKinds[uKind].pDriver->sName, LOCK_RANK_USB);
			gHostCount++;
			uFound++;
		}
		if(uFound)
		{
			snprintf(sText, sizeof(sText), "%u %s controller%s.", uFound, gKinds[uKind].pDriver->sName, (uFound == 1) ? "" : "s");
			bootStatusMsg(BMS_VERBOSE, sText);
		}
	}
	if(!gHostCount)
	{
		return;
	}
	if(!(gPool = (byte *)Mem->AllocPages(POOL_PAGES, 0)) || !Scheduler::CreateThread("USB", UsbThread, NULL, USB_STACK_SIZE)
		|| !Scheduler::CreateThread("USB poll", PollThread, NULL, USB_STACK_SIZE))
	{
		bootStatusMsg(BMS_FAIL, "Not enough memory for USB.");
		gHostCount = 0; //The BIOS keeps them.
	}
}

static bool HaveDisks(uint uDisks)
{
	return UsbDisks::Count() >= uDisks;
}

//Is the disk with this number there? Each time that there is another disk, it looks at all of them.
static bool HaveBootDisk(uint uUid)
{
	static uint uLooked = 0;
	const uint uCount = UsbDisks::Count();
	if(uCount == uLooked)
	{
		return false;
	}
	uLooked = uCount;
	for(uint uDisk = 0; uDisk < USB_DISKS; uDisk++)
	{
		SUPERBLOCK SB;
		if(UsbDisks::Transfer(uDisk, 0, 1, (byte *)&SB, NULL) && memcmp(SB.sSignature, (void *)SFS_SIGNATURE, sizeof(SB.sSignature)) == 0 && SB.uUID == uUid)
		{
			return true;
		}
	}
	return false;
}

//Until bDone(uValue), or until it is unlikely that there will be more disks.
static void WaitUntil(bool (*bDone)(uint), uint uValue)
{
	const uint uStart = GetTickCount();
	while(gHostCount && !bDone(uValue) && GetTickCount() - uStart < DISK_WAIT_TIME)
	{
		if(gStarted && gIdle && GetTickCount() - gStartedAt > SETTLE_TIME)
		{
			break;
		}
		Sleep(5);
	}
}

void USB::WaitForDisks(uint uDisks)
{
	WaitUntil(HaveDisks, uDisks);
}

void USB::WaitForBootDisk(uint uUid)
{
	WaitUntil(HaveBootDisk, uUid);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For all controllers. It runs on any CPU and without the kernel lock.
static bool Service(void)
{
	bool bAny = false;
	for(uint uHost = 0; uHost < gHostCount; uHost++)
	{
		HOST *pHost = &gHosts[uHost];
		if(!pHost->bRunning || !pHost->bInterrupts)
		{
			continue;
		}
		const uint uFlags = KLock_Acquire(&pHost->Lock);
		if(pHost->pDriver->Acknowledge(pHost))
		{
			pHost->uInterrupts++;
			pHost->pDriver->Check(pHost);
			bAny = true;
		}
		KLock_Release(&pHost->Lock, uFlags);
	}
	return bAny;
}

//The same for messages.
static void Interrupted(struct regs *r)
{
	(void)r;
	(void)Service();
}

void USB::StartInterrupts(BootStatusMsg bootStatusMsg)
{
	uint uVector = 0;			//All controllers that send messages use the same one.
	uint uLines = 0;			//The IRQs that belong to this driver, as bits.
	for(uint uHost = 0; uHost < gHostCount; uHost++)
	{
		HOST *pHost = &gHosts[uHost];
		const byte uIrq = PCI::Irq(&pHost->Pci);
		char sText[80];
		pHost->uIrq = 0xFF;
		if(Smp::IsApicEnabled() && PCI::Capability(&pHost->Pci, PCI_CAP_MSI)
			&& (uVector || (uVector = IRQ_AllocateVector("USB", Interrupted, false)) != 0)
			&& PCI::EnableMsi(&pHost->Pci, Scheduler::GetCpu(0)->uApicId, uVector))
		{
			pHost->bRouted = true;
			snprintf(sText, sizeof(sText), "%s interrupts with messages.", pHost->pDriver->sName);
		}
		else if(uIrq < 16)
		{
			//Who knows what the BIOS lets the controller do on its line, until it is started here.
			for(uint uStart = GetTickCount(); !pHost->bStarted && GetTickCount() - uStart < DISK_WAIT_TIME;)
			{
				Sleep(1);
			}
			pHost->bRouted = (uLines & (1u << uIrq)) || IRQ_InstallPci(bootStatusMsg, uIrq, "USB", Service);
			pHost->uIrq = uIrq;
			uLines |= pHost->bRouted ? 1u << uIrq : 0;
			snprintf(sText, sizeof(sText), "%s interrupts with IRQ %u.", pHost->pDriver->sName, (uint)uIrq);
		}
		if(!pHost->bRouted)
		{
			snprintf(sText, sizeof(sText), "%s is polled.", pHost->pDriver->sName);
		}
		bootStatusMsg(BMS_VERBOSE, sText);
		Serial->Log("USB: %s", sText);
		EnableInterrupts(pHost);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint USB::ControllerCount(void)
{
	return gHostCount;
}

bool USB::HasController(uint uBus, uint uDevice, uint uFunction)
{
	for(uint uHost = 0; uHost < gHostCount; uHost++)
	{
		const PCIDEVICE *pPci = &gHosts[uHost].Pci;
		if(pPci->uBus == uBus && pPci->uDevice == uDevice && pPci->uFunction == uFunction)
		{
			return true;
		}
	}
	return false;
}

bool USB::IsBroken(void)
{
	return gBroken || UsbDisks::IsBroken();
}

void USB::Poll(void)
{
	for(uint uHost = 0; uHost < gHostCount; uHost++)
	{
		CheckHost(&gHosts[uHost]);
	}
}

void USB::Wake(void)
{
	if(gHostCount)
	{
		Scheduler::WakeAll(&gQueue);
	}
}

void USB::Stop(void)
{
	gStopped = true;
	for(uint uHost = 0; uHost < gHostCount; uHost++)
	{
		HOST *pHost = &gHosts[uHost];
		if(pHost->bRunning)
		{
			const uint uFlags = KLock_Acquire(&pHost->Lock);
			pHost->bRunning = false;
			KLock_Release(&pHost->Lock, uFlags);
			pHost->pDriver->Stop(pHost);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
