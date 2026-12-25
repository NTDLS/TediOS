////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VMBUS_H_
#define _VMBUS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Talks to Hyper-V over the VMBus, when the kernel runs in one of its virtual machines. Does nothing anywhere else.

    Hyper-V offers devices, each with a number that says what it is (VMBUSSERVICE.uType). The kernel opens a channel to those
        in gChannels in VMBus.cpp. A channel is memory that both sides can see, with a ring for each direction. Packets go
        through the rings, and an interrupt says that there is something in one.

    A device with a lot to do can have more channels, which it offers when its driver asks for them. Each one interrupts another CPU. The
        first one is the "primary" channel, the others have a number from 1 on.

    Two things go around the channels. "Messages" find the devices and open the channels. "Events" say which channels have
        something to read. Both arrive in memory that Hyper-V was told about, with an interrupt. Each CPU has such memory. The messages come
        to the first CPU, and the events of a channel to the CPU that it was opened for.

    The thread "VMBus" does the messages and reads most channels. A channel with bInInterrupt is read by the interrupt itself,
        for what must not wait, like the mouse.

    There is no complete document about this from Microsoft: the "Hypervisor Top Level Functional Specification" has the
        hypervisor calls and registers, and the drivers of Linux and FreeBSD display the rest.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct _tag_Vmbus_Channel;

typedef struct _tag_Vmbus_Service {
	const char *sName;
	byte uType[16];				//The GUID of the kind of device, as it is in memory.
	bool bInInterrupt;			//Received() is called with interrupts off, mostly by the interrupt handler.
	void (*Opened)(struct _tag_Vmbus_Channel *pChannel); //By the thread. Can be NULL.
	//A packet arrived. The data can be changed, for an answer. uId goes back in that answer.
	void (*Received)(struct _tag_Vmbus_Channel *pChannel, byte *pData, uint uBytes, ui64 uId);
	//For a device with many packets, instead of Received(): the interrupt only calls this, and the driver takes them with VMBus::Receive().
	void (*Arrived)(struct _tag_Vmbus_Channel *pChannel);
	uint uRingPages;			//The memory of the ring for each direction. 0 is enough for a few packets at a time.
	uint uMoreChannels;			//How many it can have besides the primary one. Opened() and Arrived() are called for each.
} VMBUSSERVICE;

#define VMBUS_PACKET_DATA		6
#define VMBUS_PACKET_SHARED		7		//The data is in memory that was shared, the packet says where.
#define VMBUS_PACKET_MEMORY		9		//The packet says where the memory for the data is, see VMBus::SendWithMemory().
#define VMBUS_PACKET_ANSWER		11
#define VMBUS_MAX_MEMORY		131072u

typedef struct _tag_Vmbus_Packet {	//What VMBus::Receive() found.
	uint uType;					//VMBUS_PACKET_*
	ui64 uId;
	uint uOffset;				//Where the data starts. What is before it depends on the type.
	uint uBytes;				//With what is before it.
} VMBUSPACKET;

namespace VMBus {
	bool Initialize(BootStatusMsg bootStatusMsg);		//Before the file system, which needs the disks. Returns false if this is not Hyper-V. The rest goes by itself.
	//For the drivers that are loaded, which are not in the table in VMBus.cpp. IsOffered() waits until it is known which devices there are, and uType is
	//	that of VMBUSSERVICE. The service of AddService() stays for ever. The channel is opened soon after that, see WaitForOpen(). False if there is no room.
	bool IsOffered(const byte *uType);
	bool AddService(const VMBUSSERVICE *pService);

	void StartOnOthers(void);							//After Smp::Start(): the other CPUs can get events too. Before a channel with a number is opened.

	//Puts a packet in the channel. False if there is no space.
	bool Send(struct _tag_Vmbus_Channel *pChannel, const void *pData, uint uBytes, ui64 uId, bool bWantAnswer, uint uType = VMBUS_PACKET_DATA);

	//The same with memory that Hyper-V reads or writes until it answers, like the sectors of a disk. pMemory is the start of a page, in one piece, and at most
	//	VMBUS_MAX_MEMORY. Always wants an answer.
	bool SendWithMemory(struct _tag_Vmbus_Channel *pChannel, const void *pData, uint uBytes, ui64 uId, const void *pMemory, uint uMemoryBytes);

	//Copies the next whole packet, for a service with Arrived(). False if there is none. On any CPU, but one at a time.
	bool Receive(struct _tag_Vmbus_Channel *pChannel, byte *pOut, uint uMaxBytes, VMBUSPACKET *pPacket);

	//Whether Hyper-V interrupts for new packets. Returns true if there are some already, it does not interrupt for those.
	bool AllowInterrupts(struct _tag_Vmbus_Channel *pChannel, bool bAllow);

	//Lets Hyper-V use memory of whole pages, until the channel is closed. Returns the number that the device knows it by, 0 if it failed.
	//	Only in Opened().
	uint Share(struct _tag_Vmbus_Channel *pChannel, const void *pMemory, uint uPages);

	//0 for the primary channel of a device, and the number of the others.
	uint Number(const struct _tag_Vmbus_Channel *pChannel);

	//The addresses that Hyper-V keeps free for the memory of a device, in MB.
	uint DeviceMemory(const struct _tag_Vmbus_Channel *pChannel);

	//Waits until it is known which devices there are. True if this is one of them.
	bool WaitForOffer(const VMBUSSERVICE *pService, uint uTimeout);
	//And until Opened() was called for all devices of this kind, except those that can not be opened. True if there is one.
	bool WaitForOpen(const VMBUSSERVICE *pService, uint uTimeout);

	//Closes the channel to a device, or opens it again. Returns at once, the thread does it. Also from interrupt handlers.
	void SetWanted(const VMBUSSERVICE *pService, bool bWanted);

	//Reads the channels with bInInterrupt, while interrupts are off. Only does something on the first CPU, which has their interrupts.
	void Poll(void);
}

//The devices that the kernel itself knows.
extern const VMBUSSERVICE gHeartbeatService;	//Integration.cpp
extern const VMBUSSERVICE gShutdownService;
extern const VMBUSSERVICE gMouseService;		//SyntheticMouse.cpp
extern const VMBUSSERVICE gVideoService;		//SyntheticVideo.cpp
extern const VMBUSSERVICE gKeyboardService;		//SyntheticKeyboard.cpp
extern const VMBUSSERVICE gDisksService;		//SyntheticDisks.cpp

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
