////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _I225_CPP_
#define _I225_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Intel I225 and I226, the network cards with 2.5 Gbit/s on mainboards since about 2020, with their variants I220 and I221.
        PCI Express. See Intel.h for the registers and the rings.

    The chip has a semaphore for its PHY, because its firmware uses that too, for example for remote management.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

#include "../Common/Intel.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Some of them are called I220 and I221.
#define IS_I226(uDeviceId)	((uDeviceId) == 0x125B || (uDeviceId) == 0x125C || (uDeviceId) == 0x125D || (uDeviceId) == 0x125E \
	|| (uDeviceId) == 0x3102 || (uDeviceId) == 0x5503)

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Intel I225 and I226", DRIVERKIND_NETWORK, {
	//I226, the last one is the I221.
	{ DRIVERBUS_PCI, { 0x8086, 0x125B } },
	{ DRIVERBUS_PCI, { 0x8086, 0x125C } },
	{ DRIVERBUS_PCI, { 0x8086, 0x125D } },
	{ DRIVERBUS_PCI, { 0x8086, 0x3102 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x5503 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x125E } },
	//I225, the last one is the I220.
	{ DRIVERBUS_PCI, { 0x8086, 0x15F2 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15F3 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15F8 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x0D9F } },
	{ DRIVERBUS_PCI, { 0x8086, 0x3100 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x3101 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x5502 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15F7 } }
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REG_EECD			0x0010
#define REG_PHY_POWER		0x0E14
#define REG_ENERGY			0x0E30		//Energy Efficient Ethernet.
#define REG_ENERGY_OFFER	0x0E38
#define REG_ICR				0x1500
#define REG_IMS				0x1508
#define REG_IMC				0x150C
#define REG_INT_MODE		0x1514
#define REG_INT_THROTTLE	0x1680
#define REG_SRRCTL			0x280C
#define REG_CHECKSUMS		0x5000
#define REG_RX_QUEUES		0x5818
#define REG_MANAGEMENT		0x5820
#define REG_SEMAPHORE		0x5B50
#define REG_OWNERS			0x5B5C
#define REG_UTA				0xA000		//Like REG_MTA, for normal addresses.

#define EECD_LOADED			(1u << 9)
#define PHY_POWER_LINK_OFF	(1u << 5)
#define PHY_POWER_RESET_DONE (1u << 8)
#define ENERGY_ENABLE		(7u << 16)
#define ENERGY_OFFER_ALL	(7u << 2)
#define SRRCTL_SETTINGS		((1u << 25) | (4u << 8) | 2u)	//Advanced descriptors, and buffers of 256 bytes for headers and 2 KB for frames.
#define DCTL_ENABLE			(1u << 25)
#define RXDCTL_SETTINGS		((1u << 16) | (8u << 8) | 8u)	//When descriptors are written back and fetched.
#define TXDCTL_SETTINGS		((1u << 8) | 8u)
#define MANAGEMENT_KEEP_PHY	(1u << 18)						//The firmware forbids a reset of the PHY.
#define SEMAPHORE_DRIVER	(1u << 0)
#define SEMAPHORE_FIRMWARE	(1u << 1)
#define OWNER_PHY			(1u << 1)						//The same bit 16 higher is for the firmware.

#define INT_RESET			(1u << 30)						//The card was reset, but not by us.
#define INT_WANTED			(INT_RX | INT_RX_FULL | INT_RX_LOW | INT_LINK | INT_RESET)

//How to reach more registers of the PHY, through two of the normal ones.
#define PHY_MMD_CONTROL		0x0D
#define PHY_MMD_DATA		0x0E
#define MMD_DATA			0x4000
#define MMD_NEGOTIATION		7
#define ADVERTISE_2500		0x20		//In MMD_NEGOTIATION.
#define ADVERTISE_2500_FULL	0x0080

#define MULTICAST_REGISTERS	128
#define MAX_LOGS			10			//Of errors, which could come all the time.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static IntelCard gCard;
static byte gMac[6];
static bool gIsFirstI225;	//Revision 1, see AdjustGap().
static uint gLink;			//The bits of STATUS_LINK_BITS when they last changed.
static uint gErrors;

static const ushort gPages[] = { 0x0000, 0x1000, 0x2000, 0x3000, 0x5000, 0xA000, 0xFFFF };	//Of the registers above.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ReleaseSemaphore(void)
{
	gCard.Clear(REG_SEMAPHORE, SEMAPHORE_DRIVER | SEMAPHORE_FIRMWARE);
}

//Gets the semaphore that protects REG_OWNERS. Reading it takes the part of the driver.
static bool TakeSemaphore(void)
{
	if(!gCard.WaitBits(REG_SEMAPHORE, SEMAPHORE_DRIVER, false, 100))
	{
		ReleaseSemaphore(); //We are the only driver, so what ran before us forgot it.
		if(!gCard.WaitBits(REG_SEMAPHORE, SEMAPHORE_DRIVER, false, 100))
		{
			return false;
		}
	}
	const ui64 uStart = GetMicroseconds();
	do
	{
		gCard.Set(REG_SEMAPHORE, SEMAPHORE_FIRMWARE); //It only stays if the firmware does not have it.
		if(gCard.Read(REG_SEMAPHORE) & SEMAPHORE_FIRMWARE)
		{
			return true;
		}
		gCard.Pause(50);
	}
	while(GetMicroseconds() - uStart < 100000);
	ReleaseSemaphore();
	return false;
}

//Makes the PHY ours, until ReleasePhy().
static bool TakePhy(void)
{
	for(uint uTry = 0; uTry < 200; uTry++)
	{
		if(!TakeSemaphore())
		{
			return false;
		}
		const uint uOwners = gCard.Read(REG_OWNERS);
		const bool bFree = !(uOwners & (OWNER_PHY << 16)); //Our own bit can be left from what ran before us.
		if(bFree)
		{
			gCard.Write(REG_OWNERS, uOwners | OWNER_PHY);
		}
		ReleaseSemaphore();
		if(bFree)
		{
			return true;
		}
		Delay(5);
	}
	return false;
}

static void ReleasePhy(void)
{
	if(TakeSemaphore())
	{
		gCard.Clear(REG_OWNERS, OWNER_PHY);
		ReleaseSemaphore();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Selects one of the registers that are reached through these two. PHY_MMD_DATA is this register then.
static bool SelectMmd(uint uDevice, ushort uRegister)
{
	return gCard.WritePhy(0, PHY_MMD_CONTROL, uDevice) && gCard.WritePhy(0, PHY_MMD_DATA, uRegister)
		&& gCard.WritePhy(0, PHY_MMD_CONTROL, MMD_DATA | uDevice);
}

//Resets the PHY, unless the firmware needs it, and lets it agree with the other side about the speed. That takes a few seconds,
//	which nobody waits for. Returns false if the PHY does not answer.
static bool StartPhy(void)
{
	gCard.Clear(REG_PHY_POWER, PHY_POWER_LINK_OFF);
	if(!TakePhy())
	{
		return false;
	}
	if(!(gCard.Read(REG_MANAGEMENT) & MANAGEMENT_KEEP_PHY))
	{
		const uint uControl = gCard.Read(REG_CTRL);
		gCard.Write(REG_CTRL, uControl | CTRL_PHY_RESET);
		(void)gCard.Read(REG_STATUS);
		gCard.Pause(100);
		gCard.Write(REG_CTRL, uControl);
		(void)gCard.Read(REG_STATUS);
		gCard.Pause(150);
		(void)gCard.WaitBits(REG_PHY_POWER, PHY_POWER_RESET_DONE, true, 100);
		gCard.Pause(150);
	}

	ushort uControl = 0;
	ushort uAdvertise = 0;
	bool bDone = gCard.ReadPhy(0, PHY_CONTROL, &uControl)
		&& gCard.WritePhy(0, PHY_CONTROL, uControl & ~CONTROL_POWER_DOWN);
	gCard.Pause(300);
	bDone = bDone && gCard.WritePhy(0, PHY_ADVERTISE, ADVERTISE_10_100)
		&& gCard.ReadPhy(0, PHY_ADVERTISE_1000, &uAdvertise)
		&& gCard.WritePhy(0, PHY_ADVERTISE_1000, (uAdvertise & ~ADVERTISE_1000_HALF) | ADVERTISE_1000_FULL)
		&& SelectMmd(MMD_NEGOTIATION, ADVERTISE_2500)
		&& gCard.ReadPhy(0, PHY_MMD_DATA, &uAdvertise)
		&& gCard.WritePhy(0, PHY_MMD_DATA, uAdvertise | ADVERTISE_2500_FULL)
		&& gCard.WritePhy(0, PHY_MMD_CONTROL, 0)
		&& gCard.WritePhy(0, PHY_CONTROL, (uControl & ~CONTROL_POWER_DOWN) | CONTROL_NEGOTIATE | CONTROL_RESTART);
	ReleasePhy();
	return bDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Resets the card, but not the PHY. It loads its MAC address again.
static void Reset(void)
{
	gCard.Write(REG_IMC, 0xFFFFFFFFu);
	gCard.Stop();
	gCard.Set(REG_CTRL, CTRL_RESET);
	Delay(2);
	(void)gCard.WaitBits(REG_EECD, EECD_LOADED, true, 100);
	gCard.Write(REG_IMC, 0xFFFFFFFFu);
	gCard.Write(REG_ICR, gCard.Read(REG_ICR)); //Nothing from before, reading does not always clear it.
}

//Sets everything after Reset(), with empty rings. Interrupts stay off until EnableInterrupts().
static void Configure(void)
{
	gCard.Set(REG_CTRL_EXT, CTRL_EXT_DRIVER);
	gCard.Write(REG_WUC, 0);
	gCard.SetFilter(gMac, MULTICAST_REGISTERS);
	for(uint uEntry = 0; uEntry < MULTICAST_REGISTERS; uEntry++)
	{
		gCard.Write(REG_UTA + uEntry * 4, 0);
	}
	gCard.Change(REG_CTRL, CTRL_FORCE_SPEED | CTRL_FORCE_DUPLEX | CTRL_RX_PAUSE | CTRL_TX_PAUSE, CTRL_SLU);
	gCard.Clear(REG_ENERGY_OFFER, ENERGY_OFFER_ALL); //No Energy Efficient Ethernet.
	gCard.Clear(REG_ENERGY, ENERGY_ENABLE);
	gCard.Write(REG_INT_MODE, 0);		//One interrupt for everything, which does not wait.
	gCard.Write(REG_INT_THROTTLE, 0);
	gCard.Write(REG_RX_QUEUES, 0);		//All received frames go into one ring.
	gCard.Write(REG_CHECKSUMS, 0);

	gCard.Write(REG_RXDCTL, 0);
	gCard.Write(REG_TXDCTL, 0);
	(void)gCard.Read(REG_STATUS);
	gCard.StartRings();
	gCard.Write(REG_SRRCTL, SRRCTL_SETTINGS);
	gCard.Write(REG_TXDCTL, TXDCTL_SETTINGS | DCTL_ENABLE);
	gCard.Change(REG_TCTL, TCTL_COLLISIONS, TCTL_SETTINGS);
	gCard.Write(REG_RCTL, RCTL_ENABLE | RCTL_BROADCAST | RCTL_STRIP_CRC);
	gCard.Write(REG_RXDCTL, RXDCTL_SETTINGS | DCTL_ENABLE);
	(void)gCard.WaitBits(REG_RXDCTL, DCTL_ENABLE, true, 10);
	(void)gCard.WaitBits(REG_TXDCTL, DCTL_ENABLE, true, 10);
	gCard.StartRx(); //The card forgets it if the ring is not enabled yet.
	gLink = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The first I225 loses frames at 2.5 Gbit/s that come with the smallest gap that is allowed. Intel says that both sides have to leave a larger one.
static void AdjustGap(uint uLink)
{
	if(gIsFirstI225)
	{
		gCard.Change(REG_TIPG, TIPG_GAP, (uLink & STATUS_SPEED_2500) ? 11 : 8);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool I225Send(const byte *pFrame, uint uLength, uint uQueue)
{
	return gCard.Send(pFrame, uLength);
}

static uint I225Receive(byte *pOut, uint uQueue)
{
	return gCard.Receive(pOut);
}

//Clears the reasons for the interrupt, and looks after the card.
static void I225Acknowledge(void)
{
	const uint uReasons = gCard.Read(REG_ICR);
	if(uReasons == 0xFFFFFFFFu)
	{
		return; //It does not answer anymore.
	}
	gCard.Write(REG_ICR, uReasons); //Reading does not always clear it.

	if((uReasons & INT_RESET) || gCard.IsStuck())
	{
		if(gErrors++ < MAX_LOGS)
		{
			Serial->Log("Network: the card stopped (%x), it starts again.", uReasons);
		}
		Reset();
		Configure();
	}

	const uint uLink = gCard.Read(REG_STATUS) & STATUS_LINK_BITS;
	if(uLink != gLink)
	{
		gLink = uLink;
		AdjustGap(uLink);
	}
}

static void I225EnableInterrupts(uint uQueue)
{
	gCard.Write(REG_IMS, INT_WANTED);
}

static void I225DisableInterrupts(uint uQueue)
{
	gCard.Write(REG_IMC, 0xFFFFFFFFu);
	(void)gCard.Read(REG_STATUS); //The card has to let go of its line before the handler ends.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool StartDriver(DRIVERSTART *pStart)
{
	NETDEVICE *pDevice = pStart->pNetwork;
	const PCIDEVICE *pPci = pStart->pPci;
	const bool bI225 = !IS_I226(pPci->uDeviceId);
	if(!gCard.Map(pPci, gPages))
	{
		Serial->Log("Network: the registers of the Intel I225 are at an address that TediOS can not use.");
		return false;
	}
	PCI::PowerOn(pPci);
	PCI::Enable(pPci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);
	gIsFirstI225 = (bI225 && (PCI::Read(pPci, 0x08) & 0xFF) < 2);

	Reset();
	if(!gCard.ReadMacAddress(gMac))
	{
		Serial->Log("Network: the Intel card has no MAC address.");
		return false;
	}
	if(!gCard.Allocate(TX_ADVANCED))
	{
		return false;
	}
	if(!StartPhy())
	{
		Serial->Log("Network: the PHY of the Intel card does not answer.");
		return false;
	}
	Configure();

	pDevice->sName = bI225 ? "Intel I225" : "Intel I226";
	memcpy(pDevice->uMac, gMac, sizeof(gMac));
	pDevice->uIrq = PCI::Irq(pPci);
	pDevice->EnableInterrupts = I225EnableInterrupts;
	pDevice->DisableInterrupts = I225DisableInterrupts;
	pDevice->Acknowledge = I225Acknowledge;
	pDevice->Send = I225Send;
	pDevice->Receive = I225Receive;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
