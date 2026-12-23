////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _USBHOST_H_
#define _USBHOST_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the parts of USB share. The names are those of the USB specification where it has one, except these:
        - A "host" is a controller, and a "pipe" one endpoint of a device, with what the host needs for it.
        - A "transfer" moves data over a pipe. A pipe only has one at a time.

    HOST::Lock is for the transfers and the registers that go with them. The interrupt handler takes it too, and calls USBTRANSFER::pDone with it.
        Everything else is only for the thread of USB.cpp: devices come and go there, and it does all that takes long. Exceptions are UsbRun() and
        UsbControl(), which UsbDisks also calls in the threads that use a disk.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

#include "../Core/Locks.h"
#include "../Drivers/PCI.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define USB_HOSTS			12
#define USB_MAX_PORTS		64		//Of one host or hub.
#define USB_FUNCTIONS		8		//Of one device: a keyboard with a mouse in it has two.
#define USB_HUB_DEPTH		5
#define USB_PAGE			4096u

//Speeds, with the numbers that xHCI gives them.
#define USB_FULL			1		//12 MBit/s.
#define USB_LOW				2		//1.5 MBit/s.
#define USB_HIGH			3		//480 MBit/s.
#define USB_SUPER			4		//5 GBit/s or more.

#define USB_IN				0x80	//In the number of an endpoint, and in the type of a request: to the PC.

#define USB_CONTROL			0		//Types of pipes.
#define USB_BULK			2
#define USB_INTERRUPT		3

//USBTRANSFER.uStatus.
#define USB_PENDING			0
#define USB_DONE			1		//Also when the device sent less than there was room for.
#define USB_STALL			2		//The device refuses.
#define USB_ERROR			3		//It did not answer, or not in a valid way.
#define USB_CANCELLED		4		//It took too long, or the device is gone.

//What a port returns. USBPORTS.Status() clears USBPORT_CHANGED.
#define USBPORT_CONNECTED	1
#define USBPORT_CHANGED		2		//Something was plugged in or out since the last time.

//Requests of the USB specification.
#define USB_GET_STATUS		0
#define USB_CLEAR_FEATURE	1
#define USB_SET_FEATURE		3
#define USB_SET_ADDRESS		5
#define USB_GET_DESCRIPTOR	6
#define USB_SET_CONFIG		9

#define USB_TO_DEVICE		0x00	//Types of requests, with USB_IN for the direction.
#define USB_TO_INTERFACE	0x01
#define USB_TO_ENDPOINT		0x02
#define USB_CLASS_REQUEST	0x20
#define USB_CLASS_INTERFACE	0x21
#define USB_CLASS_PORT		0x23	//Of a hub.

#define USB_DESC_DEVICE		1
#define USB_DESC_CONFIG		2
#define USB_DESC_STRING		3
#define USB_DESC_INTERFACE	4
#define USB_DESC_ENDPOINT	5
#define USB_DESC_HID		0x21
#define USB_DESC_REPORT		0x22
#define USB_DESC_HUB		0x29
#define USB_DESC_SUPER_HUB	0x2A
#define USB_DESC_COMPANION	0x30	//Of an endpoint, from USB 3 on.

#define USB_CLASS_HID		3
#define USB_CLASS_DISK		8
#define USB_CLASS_HUB		9

#define USB_TIMEOUT			2000	//Milliseconds for a request.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct _tag_Usb_Host;
struct _tag_Usb_Device;
struct _tag_Usb_Transfer;

typedef struct _tag_Usb_Setup {
	byte uType;
	byte uRequest;
	ushort uValue;
	ushort uIndex;
	ushort uLength;
} __attribute__((packed)) USBSETUP;

typedef struct _tag_Usb_Pipe {
	struct _tag_Usb_Device *pDevice;
	byte uEndpoint;				//With USB_IN. 0 for the control pipe.
	byte uType;
	byte uInterval;				//As the device says it, how often it wants to be asked.
	byte uBurst;				//From USB 3 on: packets at once, minus one.
	ushort uMaxPacket;
	byte uToggle;				//For the hosts that leave counting the packets to the driver.
	volatile bool bClosing;		//No transfer can start.
	struct _tag_Usb_Transfer *pActive;
	void *pHostPipe;			//What the driver of the host has for it.
	WAITQUEUE Queue;			//Woken when a transfer has ended.
} USBPIPE;

typedef struct _tag_Usb_Transfer {
	USBPIPE *pPipe;
	USBSETUP Setup;				//Only for a control pipe.
	byte *pData;				//From UsbPages(): the host reads and writes it.
	uint uBytes;				//At most HOST.uMaxBytes.
	volatile uint uMoved;
	volatile uint uStatus;		//USB_PENDING until it has ended.
	void (*pDone)(struct _tag_Usb_Transfer *pTransfer);	//With HOST::Lock, on any CPU. NULL if someone waits for it.
	void *pContext;				//For pDone.
	struct _tag_Usb_Transfer *pNext;	//Of those that are pending on this host.
} USBTRANSFER;

//What a device can do, like being a keyboard.
typedef struct _tag_Usb_Function {
	void (*pDetach)(void *pContext);	//The device is gone.
	void *pContext;
} USBFUNCTION;

typedef struct _tag_Usb_Device {
	struct _tag_Usb_Host *pHost;
	struct _tag_Usb_Device *pHub;	//That it is connected to, NULL for a port of the host.
	byte uPort;					//Of the hub or the host, from 1.
	byte uSpeed;
	byte uAddress;
	byte uDepth;				//How many hubs are in between.
	byte uRootPort;				//Of the host, where it or its first hub is connected.
	uint uRoute;				//The ports of the hubs in between, 4 bits each.
	struct _tag_Usb_Device *pTranslator;	//A slower device behind a high speed hub: that hub translates, and at this port of it.
	byte uTranslatorPort;
	volatile bool bGone;
	ushort uVendor;
	ushort uProduct;
	byte uSerialText;			//The number of the text, 0 if there is none.
	byte *pBuffer;				//One page, for UsbControl().
	MUTEX Lock;					//One request at a time.
	USBPIPE Control;
	void *pHostDevice;
	byte uHubPorts;				//If it is a hub.
	byte uHubDelay;				//How long it needs to translate, for the host.
	USBFUNCTION Functions[USB_FUNCTIONS];
	uint uFunctions;
} USBDEVICE;

//The ports of a host or of a hub.
typedef struct _tag_Usb_Ports {
	struct _tag_Usb_Host *pHost;
	USBDEVICE *pHub;			//NULL for those of a host.
	void *pContext;
	uint uCount;
	uint (*Status)(struct _tag_Usb_Ports *pPorts, uint uPort);	//USBPORT_*. Ports count from 1.
	uint (*Reset)(struct _tag_Usb_Ports *pPorts, uint uPort);	//Returns the speed of the device. 0 if there is none, or it goes to another host.
	volatile bool bChanged;		//Someone has to look at them.
	USBDEVICE *Devices[USB_MAX_PORTS + 1];
	byte uTries[USB_MAX_PORTS + 1];
} USBPORTS;

//The driver of one kind of host. "Locked" functions are called with HOST::Lock, and do not wait.
typedef struct _tag_Usb_Host_Driver {
	const char *sName;
	bool (*Start)(struct _tag_Usb_Host *pHost);			//Takes it from the BIOS, and resets it. Fills in uPorts, and uMaxBytes.
	void (*Stop)(struct _tag_Usb_Host *pHost);
	void (*EnableInterrupts)(struct _tag_Usb_Host *pHost);
	bool (*Acknowledge)(struct _tag_Usb_Host *pHost);	//Locked. Did it interrupt? Then it lets go of its line.
	void (*Check)(struct _tag_Usb_Host *pHost);			//Locked. Calls UsbFinish() for all transfers that have ended.
	uint (*PortStatus)(USBPORTS *pPorts, uint uPort);
	uint (*ResetPort)(USBPORTS *pPorts, uint uPort);
	bool (*AddDevice)(USBDEVICE *pDevice);		//Opens the control pipe. The device has no address then, except with bAddresses.
	void (*RemoveDevice)(USBDEVICE *pDevice);
	bool (*ChangeDevice)(USBDEVICE *pDevice);	//It has another address, another uMaxPacket of its control pipe, or is known to be a hub.
	bool (*OpenPipe)(USBPIPE *pPipe);
	void (*ClosePipe)(USBPIPE *pPipe);
	bool (*Submit)(USBTRANSFER *pTransfer);		//Locked.
	void (*Cancel)(USBTRANSFER *pTransfer);		//After it, the host does not use the memory of the transfer anymore.
	void (*ResetPipe)(USBPIPE *pPipe);			//After a transfer that failed: the next one starts with packet 0, except on a control pipe.
	bool bAddresses;							//The host gives a device its address.
} USBHOSTDRIVER;

typedef struct _tag_Usb_Host {
	const USBHOSTDRIVER *pDriver;
	PCIDEVICE Pci;
	volatile byte *pRegisters;	//Or uIoBase.
	uint uRegisterBytes;
	uint uIoBase;
	void *pData;				//Of the driver.
	KLOCK Lock;
	MUTEX CommandLock;			//For the driver, for what only one thread may do at a time.
	uint uPorts;
	uint uMaxBytes;				//Of one transfer. A multiple of every packet size.
	uint uMaxPackets;			//Of one transfer, 0 if there is no limit.
	USBPORTS Ports;
	volatile bool bStarted;		//Start() is over, it may have failed.
	volatile bool bRunning;
	bool bRouted;				//Its interrupts have a way to a CPU.
	volatile bool bInterrupts;	//False while it is polled.
	byte uIrq;					//0xFF with messages.
	volatile uint uInterrupts;
	uint uSilent;				//Transfers that ended without an interrupt, while there never was one.
	USBTRANSFER *pPending;
	uint uAddresses[4];			//A bit for each address that is used.
} HOST;

//What the descriptors say about a part of a device that has a function of its own.
typedef struct _tag_Usb_Interface {
	byte uNumber;
	byte uClass;
	byte uSubClass;
	byte uProtocol;
	uint uReportBytes;			//Of the report descriptor of a keyboard or mouse.
	USBPIPE BulkIn;				//Only the numbers are filled in, for UsbOpen(). uMaxPacket is 0 if there is none.
	USBPIPE BulkOut;
	USBPIPE InterruptIn;
} USBINTERFACE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern const USBHOSTDRIVER gXhciDriver;
extern const USBHOSTDRIVER gEhciDriver;
extern const USBHOSTDRIVER gOhciDriver;
extern const USBHOSTDRIVER gUhciDriver;

//Zeroed pages below 4 GB, one after the other, and not across 64 KB if there are 16 or less. NULL if there are not enough. Only in the USB thread.
byte *UsbPages(uint uPages);
void UsbFreePages(byte *pMemory, uint uPages);

//For the drivers of the hosts:
void UsbFinish(USBTRANSFER *pTransfer, uint uStatus, uint uMoved);	//With HOST::Lock. The transfer has ended.
//Waits until bDone() is true, and calls the driver meanwhile. It is called with HOST::Lock. False after uTimeout milliseconds.
bool UsbWait(HOST *pHost, WAITQUEUE *pQueue, bool (*bDone)(void *pContext), void *pContext, uint uTimeout);
//Waits until a register has uValue in the bits of uMask.
bool UsbWaitRegister(volatile byte *pRegisters, uint uRegister, uint uMask, uint uValue, uint uTimeout);

//For what uses the devices:
bool UsbOpen(USBPIPE *pPipe, USBDEVICE *pDevice, const USBPIPE *pNumbers);
void UsbClose(USBPIPE *pPipe);				//Also ends its transfer.
bool UsbSubmit(USBTRANSFER *pTransfer);		//Starts it. pDone is called when it has ended.
bool UsbSubmitLocked(USBTRANSFER *pTransfer);	//The same in pDone.
void UsbCancel(USBTRANSFER *pTransfer);
uint UsbRun(USBTRANSFER *pTransfer, uint uTimeout);	//Starts it and waits. Returns uStatus.
bool UsbClearHalt(USBPIPE *pPipe);			//After a transfer that failed, not for the control pipe.
//Sends a request, with up to USB_PAGE bytes from or to pData. Returns how many were moved, or -1.
int UsbControl(USBDEVICE *pDevice, byte uType, byte uRequest, ushort uValue, ushort uIndex, void *pData, uint uBytes);
bool UsbAddFunction(USBDEVICE *pDevice, void (*pDetach)(void *pContext), void *pContext);

//Each of these returns false if it can not use the interface.
bool Hub_Attach(USBDEVICE *pDevice, const USBINTERFACE *pInterface);
bool UsbInput_Attach(USBDEVICE *pDevice, const USBINTERFACE *pInterface);
bool UsbDisks_Attach(USBDEVICE *pDevice, const USBINTERFACE *pInterface);

//The thread calls these again and again. True if there is more to do at once.
bool UsbScan(USBPORTS *pPorts);				//Looks for devices that were plugged in or out.
void UsbRemoveDevices(USBPORTS *pPorts);	//All of them, the hub is gone.
bool Hub_Work(void);
uint Hub_WaitTime(uint uTime);				//How long it can sleep: uTime, or less if a hub has something to look at.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

inline uint UsbRead(volatile byte *pRegisters, uint uRegister)
{
	return *(volatile uint *)(pRegisters + uRegister);
}

inline void UsbWrite(volatile byte *pRegisters, uint uRegister, uint uValue)
{
	*(volatile uint *)(pRegisters + uRegister) = uValue;
}

//The compiler may not move reads and writes of memory over this. The processor does not do that with those that matter here.
inline void UsbKeepOrder(void)
{
	__asm__ __volatile__ ("" : : : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
