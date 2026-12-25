////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _INTEL_H_
#define _INTEL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the drivers for the Intel I217 to I219 (I217.cpp) and for the I225 and I226 (I225.cpp) have in common: the access to their registers, which
        are memory, to those of the PHY, which drives the cable, and the rings of descriptors. These registers go back to the
        PRO/1000 cards of E1000.cpp, but those are used through I/O ports there.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REG_CTRL			0x0000
#define REG_STATUS			0x0008
#define REG_CTRL_EXT		0x0018
#define REG_MDIC			0x0020		//To read and write the registers of the PHY.
#define REG_RCTL			0x0100
#define REG_TCTL			0x0400
#define REG_TIPG			0x0410
#define REG_RDBAL			0x2800
#define REG_RDBAH			0x2804
#define REG_RDLEN			0x2808
#define REG_RDH				0x2810
#define REG_RDT				0x2818
#define REG_RXDCTL			0x2828
#define REG_TDBAL			0x3800
#define REG_TDBAH			0x3804
#define REG_TDLEN			0x3808
#define REG_TDH				0x3810
#define REG_TDT				0x3818
#define REG_TXDCTL			0x3828
#define REG_MTA				0x5200		//Which multicast addresses are received: none.
#define REG_RAL				0x5400		//The MAC address.
#define REG_RAH				0x5404
#define REG_WUC				0x5800

#define CTRL_MASTER_DISABLE	(1u << 2)
#define CTRL_SLU			(1u << 6)	//Set link up.
#define CTRL_FORCE_SPEED	(1u << 11)
#define CTRL_FORCE_DUPLEX	(1u << 12)
#define CTRL_RESET			(1u << 26)
#define CTRL_RX_PAUSE		(1u << 27)
#define CTRL_TX_PAUSE		(1u << 28)
#define CTRL_PHY_RESET		(1u << 31)
#define CTRL_EXT_DRIVER		(1u << 28)	//Tells the firmware that a driver has the card.
#define STATUS_FULL_DUPLEX	(1u << 0)
#define STATUS_LINK			(1u << 1)
#define STATUS_SPEED_100	(1u << 6)
#define STATUS_SPEED_1000	(1u << 7)
#define STATUS_MASTER		(1u << 19)
#define STATUS_SPEED_2500	(1u << 22)	//I225 and I226, together with STATUS_SPEED_1000.
#define STATUS_LINK_BITS	(STATUS_FULL_DUPLEX | STATUS_LINK | STATUS_SPEED_100 | STATUS_SPEED_1000 | STATUS_SPEED_2500)
#define RCTL_ENABLE			(1u << 1)
#define RCTL_BROADCAST		(1u << 15)
#define RCTL_STRIP_CRC		(1u << 26)
#define TCTL_ENABLE			(1u << 1)
#define TCTL_PAD			(1u << 3)
#define TCTL_COLLISIONS		(0x3FFFFu << 4)	//For a cable that only one side can use at once: how often to try, and how long a collision can take.
#define TCTL_SETTINGS		(TCTL_ENABLE | TCTL_PAD | (15u << 4) | (63u << 12) | (1u << 24))
#define RAH_VALID			(1u << 31)
#define TIPG_GAP			0x3FFu			//Between two frames, in bytes and without some that the card adds.

//The bits of the interrupt registers, which are at other places.
#define INT_LINK			0x0004
#define INT_RX_LOW			0x0010
#define INT_RX_FULL			0x0040
#define INT_RX				0x0080

//The registers of every PHY.
#define PHY_CONTROL			0x00
#define PHY_ID_1			0x02
#define PHY_ID_2			0x03
#define PHY_ADVERTISE		0x04
#define PHY_ADVERTISE_1000	0x09
#define CONTROL_POWER_DOWN	0x0800
#define CONTROL_NEGOTIATE	0x1000
#define CONTROL_RESTART		0x0200
#define ADVERTISE_10_100	0x01E1
#define ADVERTISE_1000_FULL	0x0200
#define ADVERTISE_1000_HALF	0x0100

//For uTxCommand. It is the word of a descriptor for sending that also has the length.
#define TX_END_OF_FRAME		(1u << 24)
#define TX_ADD_CRC			(1u << 25)
#define TX_REPORT			(1u << 27)
#define TX_ADVANCED			((3u << 20) | (1u << 29))	//The newer kind of descriptor, which also has the length of the whole frame.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Intel_Desc {
	volatile uint uWords[4];
} INTELDESC;

//One card, with its registers and its two rings of descriptors.
class IntelCard {
public:
	//Makes the pages with these registers available, uPages ends with 0xFFFF. Returns false if they are at an address that can not be used.
	bool Map(const PCIDEVICE *pPci, const ushort *pPages);

	uint Read(uint uRegister);
	void Write(uint uRegister, uint uValue);
	void Set(uint uRegister, uint uBits);
	void Clear(uint uRegister, uint uBits);
	void Change(uint uRegister, uint uMask, uint uBits);	//Clears the bits of uMask, and then sets uBits.
	void Pause(uint uMicroseconds);							//Waits without letting anything else run.
	//Waits until all of these bits are set, or clear. Returns false if that takes longer than uMilliSeconds.
	bool WaitBits(uint uRegister, uint uBits, bool bSet, uint uMilliSeconds);

	//Registers 0 to 31 of the PHY with this address. False if it does not answer.
	bool ReadPhy(uint uAddress, uint uRegister, ushort *pOut);
	bool WritePhy(uint uAddress, uint uRegister, ushort uValue);

	void Stop(void);				//Receives and sends nothing anymore, so the card can be reset.
	bool ReadMacAddress(byte *pOut);	//What the card loaded after its reset. False if it has none.
	void SetFilter(const byte *pMac, uint uMulticastRegisters);	//Receives only for this address, and broadcasts.

	bool Allocate(uint uTxCommand);	//The rings, once while the kernel starts. False if there is not enough memory.
	void StartRings(void);			//Empties them and gives their addresses to the card.
	void StartRx(void);				//Gives the empty buffers to the card, once it receives.
	void SendNothing(void);			//Lets the card read a descriptor without the end of a frame.

	bool Send(const byte *pFrame, uint uLength);
	uint Receive(byte *pOut);		//Copies one frame and returns its size, 0 if there is none.
	bool IsStuck(void);				//Has the card not sent a frame for seconds, although there is a link? To be asked again and again.

private:
	bool AccessPhy(uint uCommand, ushort *pOut);
	void GiveRx(uint uDesc);

	volatile byte *pRegisters;
	uint uTxCommand;
	INTELDESC *pRx;
	INTELDESC *pTx;
	byte *pRxBuffers;
	byte *pTxBuffers;
	uint uRxNext;
	uint uTxNext;
	uint uTxOldest;					//The first one that was not sent yet when IsStuck() looked. uTxNext if all were.
	ui64 uTxProgress;				//When that changed.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
