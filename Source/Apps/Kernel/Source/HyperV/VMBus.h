////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VMBUS_H_
#define _VMBUS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Talks to Hyper-V over the VMBus, when the kernel runs in one of its virtual machines. Does nothing anywhere else.

    Hyper-V offers devices, each with a number that says what it is (VMBUSSERVICE.uType). The kernel opens a channel to those
        in gChannels in VMBus.cpp. A channel is memory that both sides can see, with a ring for each direction. Packets go
        through the rings, and an interrupt says that there is something in one.

    Two things go around the channels. "Messages" find the devices and open the channels. "Events" say which channels have
        something to read. Both arrive in memory that Hyper-V was told about, with the interrupt VMBUS_VECTOR.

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
} VMBUSSERVICE;

namespace VMBus {
	bool Initialize(BootStatusMsg bootStatusMsg);		//After the other CPUs have started. Returns false if this is not Hyper-V. The rest goes by itself.
	void HandleInterrupt(void);	//VMBUS_VECTOR.

	//Puts a packet in the channel. False if there is no space.
	bool Send(struct _tag_Vmbus_Channel *pChannel, const void *pData, uint uBytes, ui64 uId, bool bWantAnswer);

	//Closes the channel to a device, or opens it again. Returns at once, the thread does it. Also from interrupt handlers.
	void SetWanted(const VMBUSSERVICE *pService, bool bWanted);
}

//The devices that we know.
extern const VMBUSSERVICE gHeartbeatService;	//Integration.cpp
extern const VMBUSSERVICE gShutdownService;
extern const VMBUSSERVICE gMouseService;		//SyntheticMouse.cpp

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
