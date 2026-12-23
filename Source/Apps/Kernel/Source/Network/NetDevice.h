////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NETDEVICE_H_
#define _NETDEVICE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the network stack needs from a network card: send a frame, and take the next received one.

    The card interrupts when a frame arrives. The interrupt handler of the stack only tells the card to be silent and wakes the
        network thread of that queue, so the rest of a driver never runs in an interrupt. The thread calls Acknowledge(), takes all
        received frames, and allows the interrupt again. A card without an interrupt (uIrq is NO_IRQ) is polled by the thread instead.

    Each driver has a Probe function that finds its card and starts it. The first card that is found is used.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ETH_MAX_FRAME		1514	//Without the CRC, which the cards add and remove.
#define ETH_MIN_FRAME		60		//Shorter frames are padded with zeros.
#define NO_IRQ				0xFF

typedef struct _tag_Net_Device {
	const char *sName;				//Like "DEC 21140 (Tulip)".
	byte uMac[6];
	uint uIOBase;					//For the log.
	byte uIrq;						//NO_IRQ if it has none or it is not known.
	bool bOwnInterrupts;			//Its interrupts do not come as an IRQ: the driver calls Network::Interrupt().
	bool bParallel;					//Several CPUs can call the functions at once, each with another uQueue. Else gDeviceLock keeps them apart.
	uint uQueues;					//Of received frames, each has its own interrupt and thread. 0 is one. uQueue below is less than this, except in Send().
	void (*EnableInterrupts)(uint uQueue);	//Lets the card interrupt for received frames, at once if one has arrived since Acknowledge().
	void (*DisableInterrupts)(uint uQueue); //In the interrupt handler, on any CPU: the card lets go of its line until EnableInterrupts(). NULL if that needs more
									//	than one write to the card, then the line is masked instead.
	void (*Acknowledge)(void);		//Clears the reasons for an interrupt, before the frames are taken.
	bool (*Send)(const byte *pFrame, uint uLength, uint uQueue); //The queue is the lane that sends, up to NET_MAX_LANES. The frames of one stay in order.
	uint (*Receive)(byte *pOut, uint uQueue);	//Copies one frame of up to ETH_MAX_FRAME bytes. Returns 0 if there is none.
} NETDEVICE;

bool Synthetic_Probe(NETDEVICE *pDevice); //../HyperV/SyntheticNetwork.cpp
bool Tulip_Probe(NETDEVICE *pDevice);
bool NE2000_Probe(NETDEVICE *pDevice);
bool E1000_Probe(NETDEVICE *pDevice);
bool I217_Probe(NETDEVICE *pDevice);
bool I225_Probe(NETDEVICE *pDevice);
bool RTL8111_Probe(NETDEVICE *pDevice);
bool RTL8125_Probe(NETDEVICE *pDevice);
bool RTL8139_Probe(NETDEVICE *pDevice);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
