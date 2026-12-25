////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RTL8111_CPP_
#define _RTL8111_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Realtek 8111 and 8168, the gigabit network card on the mainboards of most PCs since about 2006. Both names are the
        same chip. PCI Express, with rings of descriptors in memory that the card reads and writes by itself, see Realtek.h.

    There are about 20 versions with the same numbers on the PCI bus. TxConfig says which one it is, see gVersions. What a
        driver has to do differs little: the version decides about the settings for receiving, and from the 8111G on there
        is a gate in front of the receiver that has to be opened.

    Realtek has no public manual for most of them. The registers are the ones that the drivers of Linux and FreeBSD use.
        Like the one of FreeBSD, this driver does not load "firmware", small corrections by Realtek for the PHY, the part of
        the chip that drives the cable.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

#include "../Common/Realtek.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Realtek 8111 and 8168", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_PCI, { 0x10EC, 0x8168 } },
	{ DRIVERBUS_PCI, { 0x10EC, 0x8161 } }
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REG_MAC				(gBase + 0x00)
#define REG_TX_RING			(gBase + 0x20)	//64 bits, like REG_RX_RING.
#define REG_COMMAND			(gBase + 0x37)
#define REG_TX_POLL			(gBase + 0x38)
#define REG_IMR				(gBase + 0x3C)
#define REG_ISR				(gBase + 0x3E)
#define REG_TX_CONFIG		(gBase + 0x40)
#define REG_RX_CONFIG		(gBase + 0x44)
#define REG_LOCK			(gBase + 0x50)
#define REG_PHY				(gBase + 0x60)	//To read and write the registers of the PHY.
#define REG_PHY_STATUS		(gBase + 0x6C)
#define REG_PHY_POWER		(gBase + 0x6F)
#define REG_OCP				(gBase + 0xB0)	//To more registers of the 8111G and later.
#define REG_MCU				(gBase + 0xD3)
#define REG_RX_MAX_SIZE		(gBase + 0xDA)
#define REG_CPLUS			(gBase + 0xE0)
#define REG_INT_MITIGATE	(gBase + 0xE2)
#define REG_RX_RING			(gBase + 0xE4)
#define REG_TX_MAX_SIZE		(gBase + 0xEC)
#define REG_MISC			(gBase + 0xF0)

#define TX_POLL_NORMAL		0x40		//There is something in the ring.

#define INT_WANTED			(INT_RX_OK | INT_RX_ERROR | INT_TX_OK | INT_TX_ERROR | INT_RX_RING_FULL | INT_RX_FIFO_FULL | INT_BUS_ERROR)

#define TX_CONFIG_AUTO_FIFO	(1u << 7)
#define RX_CONFIG_EARLY_OFF	(1u << 11)
#define RX_CONFIG_WHOLE		(7u << 13)					//8111B: only whole frames go to memory. The bits mean something else in the others.
#define RX_CONFIG_MULTI		(1u << 14)					//Fetches several descriptors at once.
#define RX_CONFIG_INT_128	(1u << 15)

enum FAMILY {
	FAMILY_B,		//The first ones.
	FAMILY_C,		//C and CP.
	FAMILY_D,		//D, DP and E.
	FAMILY_F,		//E-VL, F and 8411.
	FAMILY_G		//G, H and all after them.
};

struct VERSION {
	ushort uId;			//Bits 20 to 30 of TxConfig, with VERSION_MASK: the others are the revision.
	FAMILY Family;
	const char *sName;
};

#define VERSION_MASK		0x7C8

static const VERSION gVersions[] = {
	{ 0x300, FAMILY_B, "Realtek 8111B" },
	{ 0x380, FAMILY_B, "Realtek 8111B" },
	{ 0x3C0, FAMILY_C, "Realtek 8111C" },
	{ 0x3C8, FAMILY_C, "Realtek 8111CP" },
	{ 0x280, FAMILY_D, "Realtek 8111D" },
	{ 0x288, FAMILY_D, "Realtek 8111DP" },
	{ 0x2C0, FAMILY_D, "Realtek 8111E" },
	{ 0x2C8, FAMILY_F, "Realtek 8111E-VL" },
	{ 0x480, FAMILY_F, "Realtek 8111F" },
	{ 0x488, FAMILY_F, "Realtek 8411" },
	{ 0x4C0, FAMILY_G, "Realtek 8111G" },
	{ 0x500, FAMILY_G, "Realtek 8111EP" },
	{ 0x508, FAMILY_G, "Realtek 8111GU" },
	{ 0x540, FAMILY_G, "Realtek 8111H" },
	{ 0x548, FAMILY_G, "Realtek 8111FP" },
	{ 0x5C8, FAMILY_G, "Realtek 8411B" },
	{ 0x6C0, FAMILY_G, "Realtek 8168M" }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint gBase;
static const VERSION *gVersion;
static byte gMac[6];
static RealtekRings gRings;
static uint gErrors;


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Waits until these bits of a register are set, or clear. Returns false if that takes longer than uMilliSeconds.
static bool WaitBits(uint uRegister, uint uBits, bool bSet, uint uMilliSeconds)
{
	const ui64 uStart = GetMicroseconds();
	for(;;)
	{
		const uint uValue = inportl(uRegister & ~3u) >> ((uRegister & 3) * 8);
		if((uValue & uBits) == (bSet ? uBits : 0))
		{
			return true;
		}
		if(GetMicroseconds() - uStart > uMilliSeconds * 1000)
		{
			return false;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Tells the card that there is something in the ring.
static void PollTx(void)
{
	outportb(REG_TX_POLL, TX_POLL_NORMAL);
}

static bool HasLink(void)
{
	return (inportb(REG_PHY_STATUS) & PHY_STATUS_LINK) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The chip needs a moment after each access to the PHY, also when it says that it is done.
static void PausePhy(void)
{
	const ui64 uStart = GetMicroseconds();
	while(GetMicroseconds() - uStart < 25);
}

static ushort ReadPhy(uint uRegister)
{
	outportl(REG_PHY, uRegister << 16);
	const bool bDone = WaitBits(REG_PHY, 1u << 31, true, 2);
	const uint uValue = inportl(REG_PHY);
	PausePhy();
	return bDone ? (uValue & 0xFFFF) : 0;
}

static void WritePhy(uint uRegister, ushort uValue)
{
	outportl(REG_PHY, (1u << 31) | (uRegister << 16) | uValue);
	(void)WaitBits(REG_PHY, 1u << 31, false, 2);
	PausePhy();
}

//Wakes the PHY, and lets it agree with the other side about the speed. That takes seconds, so a link that is there already stays.
static void StartPhy(void)
{
	if(gVersion->Family == FAMILY_D)
	{
		outportb(REG_PHY_POWER, inportb(REG_PHY_POWER) | 0x80);
	}
	WritePhy(PHY_PAGE, 0);

	const ushort uControl = ReadPhy(PHY_CONTROL);
	if(HasLink() && (uControl & CONTROL_NEGOTIATE) && !(uControl & CONTROL_POWER_DOWN))
	{
		return;
	}
	WritePhy(PHY_ADVERTISE, ADVERTISE_10_100);
	WritePhy(PHY_ADVERTISE_1000, ADVERTISE_1000_FULL);
	WritePhy(PHY_CONTROL, CONTROL_NEGOTIATE | CONTROL_RESTART);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Changes bits of a register behind REG_OCP.
static void ChangeOcp(uint uRegister, ushort uClear, ushort uSet)
{
	outportl(REG_OCP, uRegister << 15);
	const uint uValue = (inportl(REG_OCP) & 0xFFFF & ~(uint)uClear) | uSet;
	outportl(REG_OCP, (1u << 31) | (uRegister << 15) | uValue);
}

//The 8111G and later can still work for the BIOS, for example to wait for a frame that turns the PC on. This gets the chip back.
static void TakeFromBios(void)
{
	outportl(REG_MISC, inportl(REG_MISC) | MISC_RX_GATE);
	Delay(2);
	outportb(REG_COMMAND, inportb(REG_COMMAND) & ~(COMMAND_TX_ENABLE | COMMAND_RX_ENABLE));
	Delay(1);
	outportb(REG_MCU, inportb(REG_MCU) & ~MCU_OUT_OF_BAND);
	ChangeOcp(0xE8DE, 1u << 14, 0);
	(void)WaitBits(REG_MCU, MCU_LIST_READY, true, 5);
	ChangeOcp(0xE8DE, 0, 1u << 15);
	(void)WaitBits(REG_MCU, MCU_LIST_READY, true, 5);
}

static bool Reset(void)
{
	outportb(REG_COMMAND, COMMAND_RESET);
	return WaitBits(REG_COMMAND, COMMAND_RESET, false, 100);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Empties both rings and sets everything, after a reset. Interrupts stay off until EnableInterrupts().
static void Configure(void)
{
	const FAMILY Family = gVersion->Family;
	gRings.Empty();

	outportb(REG_LOCK, LOCK_OPEN);
	outportw(REG_CPLUS, inportw(REG_CPLUS) & CPLUS_KEEP);
	outportb(REG_TX_MAX_SIZE, (Family >= FAMILY_F) ? 0x27 : 0x3F); //In 128 bytes.
	outportw(REG_INT_MITIGATE, 0);
	outportw(REG_RX_MAX_SIZE, REALTEK_BUFFER_SIZE);
	outportl(REG_MAC + 4, gMac[4] | ((uint)gMac[5] << 8));
	outportl(REG_MAC, gMac[0] | ((uint)gMac[1] << 8) | ((uint)gMac[2] << 16) | ((uint)gMac[3] << 24));
	outportl(REG_TX_RING + 4, 0);
	outportl(REG_TX_RING, gRings.TxAddress());
	outportl(REG_RX_RING + 4, 0);
	outportl(REG_RX_RING, gRings.RxAddress());
	outportb(REG_LOCK, LOCK_CLOSED);

	if(Family == FAMILY_G)
	{
		outportl(REG_MISC, inportl(REG_MISC) & ~MISC_RX_GATE);
	}
	outportb(REG_COMMAND, COMMAND_TX_ENABLE | COMMAND_RX_ENABLE); //Before the next two, which are not taken otherwise.

	uint uRxConfig = RX_CONFIG_DMA | RX_CONFIG_ACCEPT;
	uRxConfig |= (Family == FAMILY_B) ? RX_CONFIG_WHOLE : RX_CONFIG_INT_128;
	uRxConfig |= (Family == FAMILY_C || Family >= FAMILY_F) ? RX_CONFIG_MULTI : 0;
	uRxConfig |= (Family == FAMILY_G) ? RX_CONFIG_EARLY_OFF : 0;
	outportl(REG_RX_CONFIG, uRxConfig);
	outportl(REG_TX_CONFIG, TX_CONFIG_SETTINGS | ((Family >= FAMILY_F) ? TX_CONFIG_AUTO_FIFO : 0));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool RTL8111Send(const byte *pFrame, uint uLength, uint uQueue)
{
	return gRings.Send(pFrame, uLength, PollTx, HasLink);
}

static uint RTL8111Receive(byte *pOut, uint uQueue)
{
	return gRings.Receive(pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Clears the reasons for the interrupt, and looks after the card.
static void RTL8111Acknowledge(void)
{
	const ushort uReasons = inportw(REG_ISR);
	outportw(REG_ISR, uReasons); //The bits are cleared by writing 1.

	//After an error of the bus the card does nothing anymore. The 8111B also stops when its own memory was full.
	if(uReasons != 0xFFFF && ((uReasons & INT_BUS_ERROR) || (gVersion->Family == FAMILY_B && (uReasons & INT_RX_FIFO_FULL))))
	{
		if(gErrors++ < REALTEK_MAX_LOGS)
		{
			Serial->Log("Network: the card stopped (%x), it starts again.", uReasons);
		}
		(void)Reset();
		Configure();
		return;
	}

	//The card can miss that there is a new frame to send if it is told while it finishes the one before it.
	if(gRings.IsSending())
	{
		PollTx();
	}
}

static void RTL8111EnableInterrupts(uint uQueue)
{
	outportw(REG_IMR, INT_WANTED);
}

static void RTL8111DisableInterrupts(uint uQueue)
{
	outportw(REG_IMR, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool StartDriver(DRIVERSTART *pStart)
{
	NETDEVICE *pDevice = pStart->pNetwork;
	const PCIDEVICE *pPci = pStart->pPci;
	gBase = PCI::IOBase(pPci);
	if(!gBase)
	{
		return false;
	}
	PCI::PowerOn(pPci);
	PCI::Enable(pPci, PCI_COMMAND_IO | PCI_COMMAND_BUSMASTER);

	const uint uId = (inportl(REG_TX_CONFIG) >> 20) & VERSION_MASK;
	gVersion = NULL;
	for(uint uVersion = 0; uVersion < sizeof(gVersions) / sizeof(gVersions[0]); uVersion++)
	{
		if(gVersions[uVersion].uId == uId)
		{
			gVersion = &gVersions[uVersion];
		}
	}
	if(!gVersion)
	{
		Serial->Log("Network: a Realtek card of an unknown version, %x.", uId);
		return false;
	}

	outportw(REG_IMR, 0);
	if(gVersion->Family == FAMILY_G)
	{
		TakeFromBios();
	}
	if(!Reset())
	{
		Serial->Log("Network: the reset of the Realtek card does not end.");
		return false;
	}
	outportw(REG_IMR, 0);		//No interrupts until EnableInterrupts().
	outportw(REG_ISR, 0xFFFF);

	uint uSum = 0;
	for(uint uByte = 0; uByte < 6; uByte++)
	{
		gMac[uByte] = inportb(REG_MAC + uByte);
		uSum += gMac[uByte];
	}
	if(uSum == 0 || (gMac[0] & 1)) //Nothing, or a group address.
	{
		Serial->Log("Network: the Realtek card has no MAC address.");
		return false;
	}
	if(!gRings.Allocate())
	{
		return false;
	}
	StartPhy();
	Configure();

	pDevice->sName = gVersion->sName;
	memcpy(pDevice->uMac, gMac, sizeof(gMac));
	pDevice->uIOBase = gBase;
	pDevice->uIrq = PCI::Irq(pPci);
	pDevice->EnableInterrupts = RTL8111EnableInterrupts;
	pDevice->DisableInterrupts = RTL8111DisableInterrupts;
	pDevice->Acknowledge = RTL8111Acknowledge;
	pDevice->Send = RTL8111Send;
	pDevice->Receive = RTL8111Receive;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
