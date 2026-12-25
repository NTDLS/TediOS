////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _REALTEK_H_
#define _REALTEK_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the Realtek 8111 (RTL8111.cpp) and 8125 (RTL8125.cpp) have in common: the rings of descriptors in memory, and the
        meaning of many bits. Only their registers are at other places.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COMMAND_TX_ENABLE	0x04
#define COMMAND_RX_ENABLE	0x08
#define COMMAND_RESET		0x10
#define COMMAND_STOP		0x80
#define LOCK_OPEN			0xC0		//The settings can be changed.
#define LOCK_CLOSED			0x00
#define PHY_STATUS_LINK		0x02
#define MCU_LIST_READY		0x02
#define MCU_OUT_OF_BAND		0x80		//The chip still works for the BIOS, and not for us.
#define MISC_RX_GATE		(1u << 19)	//Nothing is received while it is set.
#define CPLUS_KEEP			0x2003		//Not the checksums and VLAN tags of the card.

#define INT_RX_OK			0x0001
#define INT_RX_ERROR		0x0002
#define INT_TX_OK			0x0004
#define INT_TX_ERROR		0x0008
#define INT_RX_RING_FULL	0x0010
#define INT_RX_FIFO_FULL	0x0040
#define INT_BUS_ERROR		0x8000

#define TX_CONFIG_SETTINGS	((3u << 24) | (7u << 8))	//The normal gap between frames, unlimited DMA bursts.
#define RX_CONFIG_ACCEPT	0x0A						//Our address and broadcasts.
#define RX_CONFIG_DMA		(7u << 8)

//The registers of every PHY.
#define PHY_CONTROL			0x00
#define PHY_ADVERTISE		0x04
#define PHY_ADVERTISE_1000	0x09
#define PHY_PAGE			0x1F
#define CONTROL_POWER_DOWN	0x0800
#define CONTROL_NEGOTIATE	0x1000
#define CONTROL_RESTART		0x0200
#define CONTROL_RESET		0x8000
#define ADVERTISE_10_100	0x01E1
#define ADVERTISE_1000_FULL	0x0200

#define REALTEK_BUFFER_SIZE	1536
#define REALTEK_MAX_LOGS	10			//Of errors, which could come all the time.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Realtek_Desc {
	volatile uint uStatus;
	volatile uint uVlan;
	volatile uint uAddressLow;
	volatile uint uAddressHigh;
} REALTEKDESC;

//The two rings of a card, and the buffers of their frames.
class RealtekRings {
public:
	bool Allocate(void);		//Once, while the kernel starts. False if there is not enough memory.
	void Empty(void);			//Before the card gets the addresses. What was in the rings is lost.
	uint TxAddress(void);		//For the card.
	uint RxAddress(void);

	//pPoll tells the card that there is something to send, and pHasLink says if there is a cable.
	bool Send(const byte *pFrame, uint uLength, void (*pPoll)(void), bool (*pHasLink)(void));
	bool IsSending(void);		//Is there a frame that the card has not sent yet?
	uint Receive(byte *pOut);	//Copies one frame and returns its size, 0 if there is none.

private:
	void GiveRx(uint uDesc);

	REALTEKDESC *pRx;
	REALTEKDESC *pTx;
	byte *pRxBuffers;
	byte *pTxBuffers;
	uint uRxNext;
	uint uTxNext;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
