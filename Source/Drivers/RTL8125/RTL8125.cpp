////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RTL8125_CPP_
#define _RTL8125_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Realtek 8125, the network card with 2.5 Gbit/s on the mainboards of many PCs since about 2019, also as the "Killer
        E3000". It works like the 8111, with the same rings of descriptors, see Realtek.h, but:

        - Its registers are memory (64 KB, of which we use a few pages), because the I/O ports only reach the first 256 bytes.
        - Those for the interrupts and for sending are at other places.
        - It needs many settings before it works well. Nobody outside of Realtek knows what most of them mean. They are in the
          tables below, and are the ones that the drivers of Linux and OpenBSD agree on, or else those of Linux.

    Like Linux without its firmware files, this driver works with the software that is in the chip already.

    There are four kinds of registers. The normal ones, and three that are reached through these: those of the MAC (behind
        REG_OCP), of the PHY, which drives the cable (REG_PHY_OCP), and of the PCI Express connection (REG_PCIE_PHY).
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

#include "../Common/Realtek.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Realtek 8125", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_PCI, { 0x10EC, 0x8125 } },
	{ DRIVERBUS_PCI, { 0x10EC, 0x8162 } },
	{ DRIVERBUS_PCI, { 0x10EC, 0x3000 } }
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REG_MAC				0x0000
#define REG_TX_RING			0x0020	//64 bits, like REG_RX_RING.
#define REG_INT_CONFIG_0	0x0034
#define REG_COMMAND			0x0037
#define REG_IMR				0x0038
#define REG_ISR				0x003C
#define REG_TX_CONFIG		0x0040
#define REG_RX_CONFIG		0x0044
#define REG_LOCK			0x0050
#define REG_CONFIG_1		0x0052
#define REG_CONFIG_2		0x0053
#define REG_CONFIG_3		0x0054
#define REG_CONFIG_5		0x0056
#define REG_PHY_STATUS		0x006C
#define REG_PHY_POWER		0x006F
#define REG_INT_CONFIG_1	0x007A
#define REG_PCIE_PHY		0x0080
#define REG_TX_POLL			0x0090
#define REG_OCP				0x00B0
#define REG_PHY_OCP			0x00B8
#define REG_MCU				0x00D3
#define REG_RX_MAX_SIZE		0x00DA
#define REG_CPLUS			0x00E0
#define REG_FIFO_STATUS		0x00E2
#define REG_RX_RING			0x00E4
#define REG_MISC			0x00F0
#define REG_UNKNOWN_382		0x0382
#define REG_INT_DELAYS		0x0A00	//One of 32 bits for each queue, how long an interrupt waits for more frames.
#define REG_UNKNOWN_1880	0x1880
#define REG_MAC_BACKUP		0x19E0	//The address that the card came with.
#define REG_RSS_CONTROL		0x4500
#define REG_QUEUES			0x4800

#define TX_POLL_QUEUE_0		0x0001
#define CONFIG_1_SPEED_DOWN	0x10
#define CONFIG_2_CLOCK_REQ	0x80
#define CONFIG_3_L23		0x02
#define CONFIG_5_ASPM		0x01
#define MCU_FIFOS_EMPTY		0x30
#define FIFO_STATUS_IDLE	0x0103
#define PHY_POWER_ON		0xC0
#define RX_CONFIG_FETCH_8	(8u << 27)	//Descriptors at once.
#define RX_CONFIG_PAUSE		(1u << 11)	//Not for the 8125A.

#define INT_WANTED			(INT_RX_OK | INT_RX_ERROR | INT_TX_OK | INT_TX_ERROR | INT_RX_RING_FULL | INT_BUS_ERROR)

//Registers of the PHY.
#define PHY_STANDARD(n)		(0xA400 + (n) * 2)	//Those that every PHY has, like PHY_CONTROL.
#define PHY_STATE			0xA420
#define PHY_STATE_RUNNING	3
#define PHY_ADVERTISE_2500	0xA5D4
#define ADVERTISE_2500_FULL	0x0080
#define PHY_PARAMETER_A		0xA436				//The number of a parameter, its value is in the next register.
#define PHY_PARAMETER_B		0xB87C

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum KIND {
	KIND_MAC,		//A register of the MAC.
	KIND_PHY,		//Of the PHY.
	KIND_PHY_A,		//A parameter behind PHY_PARAMETER_A.
	KIND_PHY_B,		//Behind PHY_PARAMETER_B.
	KIND_PCIE		//Of the PCI Express connection.
};

struct SETTING {
	byte uKind;			//A KIND.
	ushort uRegister;
	ushort uClear;		//These bits are cleared, and then those of uSet are set. ALL writes the whole register.
	ushort uSet;
};

#define ALL					0xFFFF

enum FAMILY {
	FAMILY_A,
	FAMILY_B,
	FAMILY_BP,
	FAMILY_CP,
	FAMILY_D
};

struct VERSION {
	ushort uId;			//Bits 20 to 30 of TxConfig, with VERSION_MASK.
	FAMILY Family;
	const char *sName;
};

#define VERSION_MASK		0x7CF

static const VERSION gVersions[] = {
	{ 0x609, FAMILY_A, "Realtek 8125A" },
	{ 0x641, FAMILY_B, "Realtek 8125B" },
	{ 0x681, FAMILY_BP, "Realtek 8125BP" },
	{ 0x688, FAMILY_D, "Realtek 8125D" },
	{ 0x689, FAMILY_D, "Realtek 8125D" },
	{ 0x68A, FAMILY_D, "Realtek 8125K" },
	{ 0x68B, FAMILY_D, "Realtek 9151A" },
	{ 0x708, FAMILY_CP, "Realtek 8125CP" }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For the MAC of all versions, each time that it starts.
static const SETTING gMacSettings[] = {
	{ KIND_MAC, 0xD40A, 0x0010, 0x0000 },	//Does not save power while the PC sleeps.
	{ KIND_MAC, 0xC140, ALL, 0xFFFF },
	{ KIND_MAC, 0xC142, ALL, 0xFFFF },
	{ KIND_MAC, 0xD3E2, 0x0FFF, 0x03A9 },
	{ KIND_MAC, 0xD3E4, 0x00FF, 0x0000 },
	{ KIND_MAC, 0xE860, 0x0000, 0x0080 },
	{ KIND_MAC, 0xEB58, 0x0001, 0x0000 },	//The descriptors for sending of Realtek.h, and not a newer kind.
	{ KIND_MAC, 0xE614, 0x0700, 0x0300 },
	{ KIND_MAC, 0xE63E, 0x0C30, 0x0020 },	//One queue for sending.
	{ KIND_MAC, 0xC0B4, 0x0000, 0x000C },
	{ KIND_MAC, 0xEB6A, 0x00FF, 0x0033 },
	{ KIND_MAC, 0xEB50, 0x03E0, 0x0040 },
	{ KIND_MAC, 0xE056, 0x00F0, 0x0000 },
	{ KIND_MAC, 0xE040, 0x1003, 0x0000 },	//Also no Energy Efficient Ethernet.
	{ KIND_MAC, 0xEA1C, 0x0007, 0x0001 },
	{ KIND_MAC, 0xE0C0, 0x4F0F, 0x4403 },
	{ KIND_MAC, 0xE052, 0x0080, 0x0068 },
	{ KIND_MAC, 0xD430, 0x0FFF, 0x047F },
	{ KIND_MAC, 0xE092, 0x00FF, 0x0000 }	//The PCI Express connection stays on.
};

//What is different for the 8125B, after gMacSettings.
static const SETTING gMacSettingsB[] = {
	{ KIND_MAC, 0xE614, 0x0700, 0x0200 },
	{ KIND_MAC, 0xE63E, 0x0C30, 0x0000 }
};

static const SETTING gPcieSettingsA[] = {
	{ KIND_PCIE, 0x04, ALL, 0xD000 }, { KIND_PCIE, 0x0A, ALL, 0x8653 }, { KIND_PCIE, 0x23, ALL, 0xAB66 },
	{ KIND_PCIE, 0x20, ALL, 0x9455 }, { KIND_PCIE, 0x21, ALL, 0x99FF }, { KIND_PCIE, 0x29, ALL, 0xFE04 },
	{ KIND_PCIE, 0x44, ALL, 0xD000 }, { KIND_PCIE, 0x4A, ALL, 0x8653 }, { KIND_PCIE, 0x63, ALL, 0xAB66 },
	{ KIND_PCIE, 0x60, ALL, 0x9455 }, { KIND_PCIE, 0x61, ALL, 0x99FF }, { KIND_PCIE, 0x69, ALL, 0xFE04 }
};

static const SETTING gPcieSettingsB[] = {
	{ KIND_PCIE, 0x0B, ALL, 0xA908 }, { KIND_PCIE, 0x1E, ALL, 0x20EB }, { KIND_PCIE, 0x4B, ALL, 0xA908 },
	{ KIND_PCIE, 0x5E, ALL, 0x20EB }, { KIND_PCIE, 0x22, 0x0030, 0x0020 }, { KIND_PCIE, 0x62, 0x0030, 0x0020 }
};

//The analog part of the PHY, before the series of WriteSeriesA() and after it.
static const SETTING gPhySettingsA1[] = {
	{ KIND_PHY, 0xAD4E, 0x0000, 0x0010 },
	{ KIND_PHY, 0xAD16, 0x03FF, 0x03FF },
	{ KIND_PHY, 0xAD32, 0x003F, 0x0006 },
	{ KIND_PHY, 0xAC08, 0x1100, 0x0000 },
	{ KIND_PHY, 0xACC0, 0x0003, 0x0002 },
	{ KIND_PHY, 0xAD40, 0x00E7, 0x0044 },
	{ KIND_PHY, 0xAC14, 0x0080, 0x0000 },
	{ KIND_PHY, 0xAC80, 0x0300, 0x0000 },
	{ KIND_PHY, 0xAC5E, 0x0007, 0x0002 },
	{ KIND_PHY, 0xAD4C, ALL, 0x00A8 },
	{ KIND_PHY, 0xAC5C, ALL, 0x01FF },
	{ KIND_PHY, 0xAC8A, 0x00F0, 0x0030 },
	{ KIND_PHY_B, 0x80A2, ALL, 0x0153 },
	{ KIND_PHY_B, 0x809C, ALL, 0x0153 }
};

static const SETTING gPhySettingsA2[] = {
	{ KIND_PHY_A, 0x8257, ALL, 0x020F },
	{ KIND_PHY_A, 0x80EA, ALL, 0x7843 },
	{ KIND_PHY, 0xD068, 0x0000, 0x2000 },
	{ KIND_PHY_A, 0x81A2, 0x0000, 0x0100 },
	{ KIND_PHY, 0xB54C, 0xFF00, 0xDB00 },
	{ KIND_PHY, 0xA454, 0x0001, 0x0000 },
	{ KIND_PHY, 0xA5D4, 0x0000, 0x0020 },
	{ KIND_PHY, 0xAD4E, 0x0010, 0x0000 },
	{ KIND_PHY, 0xA86A, 0x0001, 0x0000 }
};

static const SETTING gPhySettingsB[] = {
	{ KIND_PHY, 0xAC46, 0x00F0, 0x0090 },
	{ KIND_PHY, 0xAD30, 0x0003, 0x0001 },
	{ KIND_PHY_B, 0x80F5, ALL, 0x760E },
	{ KIND_PHY_B, 0x8107, ALL, 0x360E },
	{ KIND_PHY_B, 0x8551, 0xFF00, 0x0800 },
	{ KIND_PHY, 0xBF00, 0xE000, 0xA000 },
	{ KIND_PHY, 0xBF46, 0x0F00, 0x0300 },
	{ KIND_PHY_A, 0x8044, ALL, 0x2417 }, { KIND_PHY_A, 0x804A, ALL, 0x2417 }, { KIND_PHY_A, 0x8050, ALL, 0x2417 },
	{ KIND_PHY_A, 0x8056, ALL, 0x2417 }, { KIND_PHY_A, 0x805C, ALL, 0x2417 }, { KIND_PHY_A, 0x8062, ALL, 0x2417 },
	{ KIND_PHY_A, 0x8068, ALL, 0x2417 }, { KIND_PHY_A, 0x806E, ALL, 0x2417 }, { KIND_PHY_A, 0x8074, ALL, 0x2417 },
	{ KIND_PHY_A, 0x807A, ALL, 0x2417 },
	{ KIND_PHY, 0xA4CA, 0x0000, 0x0040 },
	{ KIND_PHY, 0xBF84, 0xE000, 0xA000 }
};

static const SETTING gPhySettingsBP[] = {
	{ KIND_PHY_A, 0x8010, 0x0800, 0x0000 },
	{ KIND_PHY_B, 0x8088, 0xFF00, 0x9000 },
	{ KIND_PHY_B, 0x808F, 0xFF00, 0x9000 },
	{ KIND_PHY_A, 0x8174, 0x2000, 0x1800 }
};

static const SETTING gPhySettingsCP[] = {
	{ KIND_PHY, 0xAD0E, 0x007F, 0x000B },
	{ KIND_PHY, 0xAD78, 0x0000, 0x0010 },
	{ KIND_PHY_B, 0x807F, 0xFF00, 0x5300 },
	{ KIND_PHY_A, 0x81B8, ALL, 0x00B4 },
	{ KIND_PHY_A, 0x81BA, ALL, 0x00E4 },
	{ KIND_PHY_A, 0x81C5, ALL, 0x0104 },
	{ KIND_PHY_A, 0x81D0, ALL, 0x054D },
	{ KIND_PHY, 0xA430, 0x0000, 0x0003 },
	{ KIND_PHY, 0xA442, 0x0000, 0x0080 }
};

//For the PHY of all versions, after their own: it does not save power, because that costs time and gives trouble with some switches.
static const SETTING gPhySettings[] = {
	{ KIND_PHY, 0xA442, 0x0000, 0x0800 },	//10 Mbit/s works.
	{ KIND_PHY, 0xA5B4, 0x8000, 0x0000 },
	{ KIND_PHY, 0xA430, 0x0004, 0x0000 },	//It does not sleep without a cable.
	{ KIND_PHY, 0xA428, 0x0280, 0x0000 },
	{ KIND_PHY, 0xA5EA, 0x0001, 0x0000 },
	{ KIND_PHY, 0xA5D0, 0x0006, 0x0000 },	//No Energy Efficient Ethernet, up to 1 Gbit/s and with 2.5.
	{ KIND_PHY, 0xA6D4, 0x0001, 0x0000 },
	{ KIND_PHY, 0xA6D8, 0x0010, 0x0000 },
	{ KIND_PHY, 0xA4A2, 0x0200, 0x0000 }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static volatile byte *gRegisters;
static const VERSION *gVersion;
static byte gMac[6];
static RealtekRings gRings;
static uint gErrors;

static const ushort gPages[] = { 0x0000, 0x1000, 0x4000 };	//Of the registers above.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static byte Read8(uint uRegister)
{
	return *(gRegisters + uRegister);
}

static ushort Read16(uint uRegister)
{
	return *(volatile ushort *)(gRegisters + uRegister);
}

static uint Read32(uint uRegister)
{
	return *(volatile uint *)(gRegisters + uRegister);
}

static void Write8(uint uRegister, byte uValue)
{
	*(gRegisters + uRegister) = uValue;
}

static void Write16(uint uRegister, ushort uValue)
{
	*(volatile ushort *)(gRegisters + uRegister) = uValue;
}

static void Write32(uint uRegister, uint uValue)
{
	*(volatile uint *)(gRegisters + uRegister) = uValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Waits without letting anything else run.
static void Pause(uint uMicroseconds)
{
	const ui64 uStart = GetMicroseconds();
	while(GetMicroseconds() - uStart < uMicroseconds);
}

//Waits until all of these bits are set, or clear. Returns false if that takes longer than uMilliSeconds.
static bool WaitBits(uint uRegister, uint uBits, bool bSet, uint uMilliSeconds)
{
	const ui64 uStart = GetMicroseconds();
	for(;;)
	{
		const uint uValue = Read32(uRegister & ~3u) >> ((uRegister & 3) * 8);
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

static ushort ReadMac(uint uRegister)
{
	Write32(REG_OCP, uRegister << 15);
	return Read32(REG_OCP) & 0xFFFF;
}

static void WriteMac(uint uRegister, ushort uValue)
{
	Write32(REG_OCP, (1u << 31) | (uRegister << 15) | uValue);
}

static ushort ReadPhy(uint uRegister)
{
	Write32(REG_PHY_OCP, uRegister << 15);
	const bool bDone = WaitBits(REG_PHY_OCP, 1u << 31, true, 2);
	return bDone ? (Read32(REG_PHY_OCP) & 0xFFFF) : 0;
}

static void WritePhy(uint uRegister, ushort uValue)
{
	Write32(REG_PHY_OCP, (1u << 31) | (uRegister << 15) | uValue);
	(void)WaitBits(REG_PHY_OCP, 1u << 31, false, 2);
}

static ushort ReadPcie(uint uRegister)
{
	Write32(REG_PCIE_PHY, uRegister << 16);
	const bool bDone = WaitBits(REG_PCIE_PHY, 1u << 31, true, 2);
	return bDone ? (Read32(REG_PCIE_PHY) & 0xFFFF) : 0;
}

static void WritePcie(uint uRegister, ushort uValue)
{
	Write32(REG_PCIE_PHY, (1u << 31) | (uRegister << 16) | uValue);
	(void)WaitBits(REG_PCIE_PHY, 1u << 31, false, 2);
	Pause(20);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ushort Changed(ushort uOld, const SETTING *pSetting)
{
	return (uOld & ~pSetting->uClear) | pSetting->uSet;
}

static void Apply(const SETTING *pSettings, uint uCount)
{
	for(const SETTING *pSetting = pSettings; pSetting < pSettings + uCount; pSetting++)
	{
		const uint uRegister = pSetting->uRegister;
		switch(pSetting->uKind)
		{
			case KIND_MAC:
				WriteMac(uRegister, Changed(ReadMac(uRegister), pSetting));
				break;
			case KIND_PHY:
				WritePhy(uRegister, Changed(ReadPhy(uRegister), pSetting));
				break;
			case KIND_PCIE:
				WritePcie(uRegister, Changed(ReadPcie(uRegister), pSetting));
				break;
			case KIND_PHY_A:
			case KIND_PHY_B:
			{
				//Writing a value moves on to the next parameter. Nobody says if reading does too, so the number is written again.
				const uint uParameter = (pSetting->uKind == KIND_PHY_A) ? PHY_PARAMETER_A : PHY_PARAMETER_B;
				WritePhy(uParameter, uRegister);
				const ushort uValue = Changed(ReadPhy(uParameter + 2), pSetting);
				WritePhy(uParameter, uRegister);
				WritePhy(uParameter + 2, uValue);
				break;
			}
		}
	}
}

#define APPLY(Settings)		Apply(Settings, sizeof(Settings) / sizeof(Settings[0]))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Tells the card that there is something in the ring.
static void PollTx(void)
{
	Write16(REG_TX_POLL, TX_POLL_QUEUE_0);
}

static bool HasLink(void)
{
	return (Read8(REG_PHY_STATUS) & PHY_STATUS_LINK) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//40 values of the 8125A for the analog part, one after the other. Those that are not here are 0.
static void WriteSeriesA(void)
{
	static const byte uValues[] = { 0x43, 0xA7, 0xD6, 0xEC, 0xF6, 0xFB, 0xFD, 0xFF, 0xBB, 0x58, 0x29, 0x13, 0x09, 0x04, 0x02 };
	WritePhy(PHY_PARAMETER_A, 0x81B3);
	for(uint uValue = 0; uValue < 40; uValue++)
	{
		WritePhy(PHY_PARAMETER_A + 2, (uValue < sizeof(uValues)) ? uValues[uValue] : 0);
	}
}

//Wakes the PHY, sets it, and lets it agree with the other side about the speed. That takes a few seconds, which nobody waits for.
static void StartPhy(void)
{
	Write8(REG_PHY_POWER, Read8(REG_PHY_POWER) | PHY_POWER_ON);
	WritePhy(PHY_STANDARD(PHY_CONTROL), CONTROL_NEGOTIATE);
	for(uint uTry = 0; (ReadPhy(PHY_STATE) & 7) != PHY_STATE_RUNNING && uTry < 100; uTry++)
	{
		Delay(1);
	}

	switch(gVersion->Family)
	{
		case FAMILY_A:
			APPLY(gPhySettingsA1);
			WriteSeriesA();
			APPLY(gPhySettingsA2);
			break;
		case FAMILY_B:
			APPLY(gPhySettingsB);
			break;
		case FAMILY_BP:
			APPLY(gPhySettingsBP);
			break;
		case FAMILY_CP:
			APPLY(gPhySettingsCP);
			break;
		case FAMILY_D:
			break; //Nothing of its own.
	}
	APPLY(gPhySettings);

	WritePhy(PHY_STANDARD(PHY_ADVERTISE), ADVERTISE_10_100);
	WritePhy(PHY_STANDARD(PHY_ADVERTISE_1000), ADVERTISE_1000_FULL);
	WritePhy(PHY_ADVERTISE_2500, ReadPhy(PHY_ADVERTISE_2500) | ADVERTISE_2500_FULL);
	WritePhy(PHY_STANDARD(PHY_CONTROL), CONTROL_RESET | CONTROL_NEGOTIATE | CONTROL_RESTART);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Stops the card in the middle of whatever it does, and resets it. The PHY goes on. Returns false if the reset does not end.
static bool StopAndReset(void)
{
	Write32(REG_IMR, 0);
	Write32(REG_RX_CONFIG, Read32(REG_RX_CONFIG) & ~0x3Fu); //Accepts nothing anymore.
	Write32(REG_MISC, Read32(REG_MISC) | MISC_RX_GATE);
	Delay(2);
	if(gVersion->Family != FAMILY_A)
	{
		Write8(REG_COMMAND, Read8(REG_COMMAND) | COMMAND_STOP);
	}
	(void)WaitBits(REG_MCU, MCU_FIFOS_EMPTY, true, 5);
	if(gVersion->Family != FAMILY_A)
	{
		(void)WaitBits(REG_FIFO_STATUS, FIFO_STATUS_IDLE, true, 5);
	}

	Write8(REG_COMMAND, COMMAND_RESET);
	const bool bDone = WaitBits(REG_COMMAND, COMMAND_RESET, false, 100);
	Write32(REG_IMR, 0);
	Write32(REG_ISR, 0xFFFFFFFFu);
	return bDone;
}

//The chip can still work for the BIOS, for example to wait for a frame that turns the PC on. This gets it back, after a reset.
static void TakeFromBios(void)
{
	Write8(REG_COMMAND, Read8(REG_COMMAND) & ~(COMMAND_TX_ENABLE | COMMAND_RX_ENABLE));
	Delay(1);
	Write8(REG_MCU, Read8(REG_MCU) & ~MCU_OUT_OF_BAND);
	WriteMac(0xE8DE, ReadMac(0xE8DE) & ~0x4000);
	(void)WaitBits(REG_MCU, MCU_LIST_READY, true, 5);
	WriteMac(0xC0AA, 0x07D0);
	WriteMac(0xC0A6, 0x0150);
	WriteMac(0xC01E, 0x5555);
	(void)WaitBits(REG_MCU, MCU_LIST_READY, true, 5);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Empties both rings and sets everything, after StopAndReset(). Interrupts stay off until EnableInterrupts().
static void Configure(void)
{
	const FAMILY Family = gVersion->Family;
	gRings.Empty();

	Write8(REG_LOCK, LOCK_OPEN);
	Write8(REG_CONFIG_2, Read8(REG_CONFIG_2) & ~CONFIG_2_CLOCK_REQ); //The PCI Express connection stays on.
	Write8(REG_CONFIG_5, Read8(REG_CONFIG_5) & ~CONFIG_5_ASPM);
	Write16(REG_CPLUS, Read16(REG_CPLUS) & CPLUS_KEEP);

	//One interrupt for everything, which does not wait.
	Write8(REG_INT_CONFIG_0, 0);
	const uint uDelays = (Family == FAMILY_B) ? 32 : 64;
	for(uint uDelay = 0; uDelay < uDelays; uDelay++)
	{
		Write32(REG_INT_DELAYS + uDelay * 4, 0);
	}
	if(Family == FAMILY_B)
	{
		Write16(REG_INT_CONFIG_1, 0);
	}

	if(Family == FAMILY_A)
	{
		APPLY(gPcieSettingsA);
	}
	else if(Family == FAMILY_B)
	{
		APPLY(gPcieSettingsB);
	}
	Write8(REG_CONFIG_3, Read8(REG_CONFIG_3) & ~CONFIG_3_L23);
	Write16(REG_UNKNOWN_382, 0x221B);
	Write32(REG_RSS_CONTROL, 0);	//All received frames go into one ring.
	Write16(REG_QUEUES, 0);
	Write8(REG_CONFIG_1, Read8(REG_CONFIG_1) & ~CONFIG_1_SPEED_DOWN);
	APPLY(gMacSettings);
	if(Family == FAMILY_B)
	{
		APPLY(gMacSettingsB);
	}
	WriteMac(0xEB54, ReadMac(0xEB54) | 1); //Empties a table for sorting frames.
	Pause(1);
	WriteMac(0xEB54, ReadMac(0xEB54) & ~1);
	Write16(REG_UNKNOWN_1880, Read16(REG_UNKNOWN_1880) & ~0x0030);
	WriteMac(0xE098, 0xC302);
	for(uint uTry = 0; (ReadMac(0xE00E) & 0x2000) && uTry < 10; uTry++)
	{
		Delay(1);
	}
	Write32(REG_MISC, Read32(REG_MISC) & ~MISC_RX_GATE);

	Write16(REG_RX_MAX_SIZE, REALTEK_BUFFER_SIZE);
	Write32(REG_MAC + 4, gMac[4] | ((uint)gMac[5] << 8));
	Write32(REG_MAC, gMac[0] | ((uint)gMac[1] << 8) | ((uint)gMac[2] << 16) | ((uint)gMac[3] << 24));
	Write32(REG_TX_RING + 4, 0);
	Write32(REG_TX_RING, gRings.TxAddress());
	Write32(REG_RX_RING + 4, 0);
	Write32(REG_RX_RING, gRings.RxAddress());
	Write8(REG_LOCK, LOCK_CLOSED);
	(void)Read8(REG_COMMAND); //Everything has arrived before it starts.

	Write8(REG_COMMAND, COMMAND_TX_ENABLE | COMMAND_RX_ENABLE);
	Write32(REG_RX_CONFIG, RX_CONFIG_FETCH_8 | RX_CONFIG_DMA | RX_CONFIG_ACCEPT | ((Family == FAMILY_A) ? 0 : RX_CONFIG_PAUSE));
	Write32(REG_TX_CONFIG, TX_CONFIG_SETTINGS);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool RTL8125Send(const byte *pFrame, uint uLength, uint uQueue)
{
	return gRings.Send(pFrame, uLength, PollTx, HasLink);
}

static uint RTL8125Receive(byte *pOut, uint uQueue)
{
	return gRings.Receive(pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Clears the reasons for the interrupt, and looks after the card.
static void RTL8125Acknowledge(void)
{
	const uint uReasons = Read32(REG_ISR);
	Write32(REG_ISR, uReasons); //The bits are cleared by writing 1.

	if(uReasons != 0xFFFFFFFFu && (uReasons & INT_BUS_ERROR)) //After that the card does nothing anymore.
	{
		if(gErrors++ < REALTEK_MAX_LOGS)
		{
			Serial->Log("Network: the card stopped (%x), it starts again.", uReasons);
		}
		(void)StopAndReset();
		Configure();
		return;
	}

	//The card can miss that there is a new frame to send if it is told while it finishes the one before it.
	if(gRings.IsSending())
	{
		PollTx();
	}
}

static void RTL8125EnableInterrupts(uint uQueue)
{
	Write32(REG_IMR, INT_WANTED);
}

static void RTL8125DisableInterrupts(uint uQueue)
{
	Write32(REG_IMR, 0);
	(void)Read32(REG_IMR); //A write to memory of a device can arrive later. The card has to let go of its line before the handler ends.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the MAC address from uRegister. Returns false if there is none.
static bool ReadMacAddress(uint uRegister)
{
	const uint uLow = Read32(uRegister);
	const uint uHigh = Read32(uRegister + 4);
	for(uint uByte = 0; uByte < 6; uByte++)
	{
		gMac[uByte] = ((uByte < 4) ? uLow >> (uByte * 8) : uHigh >> ((uByte - 4) * 8)) & 0xFF;
	}
	return (uLow || (uHigh & 0xFFFF)) && !(gMac[0] & 1); //Not a group address.
}

//Makes the registers available.
static bool MapRegisters(const PCIDEVICE *pPci)
{
	const uintptr_t uAddress = PCI::MemoryBase(pPci);
	for(uint uPage = 0; uPage < sizeof(gPages) / sizeof(gPages[0]) && uAddress; uPage++)
	{
		if(!Paging_MapRegisters(uAddress + gPages[uPage]))
		{
			return false;
		}
	}
	gRegisters = (volatile byte *)RegistersToPointer(uAddress);
	return uAddress != 0;
}

bool StartDriver(DRIVERSTART *pStart)
{
	NETDEVICE *pDevice = pStart->pNetwork;
	const PCIDEVICE *pPci = pStart->pPci;
	if(!MapRegisters(pPci))
	{
		Serial->Log("Network: the registers of the Realtek 8125 are at an address that TediOS can not use.");
		return false;
	}
	PCI::PowerOn(pPci);
	PCI::Enable(pPci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);

	const uint uId = (Read32(REG_TX_CONFIG) >> 20) & VERSION_MASK;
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
		Serial->Log("Network: a Realtek 8125 of an unknown version, %x.", uId);
		return false;
	}

	if(!StopAndReset())
	{
		Serial->Log("Network: the reset of the Realtek card does not end.");
		return false;
	}
	TakeFromBios();
	if(!ReadMacAddress(REG_MAC_BACKUP) && !ReadMacAddress(REG_MAC))
	{
		Serial->Log("Network: the Realtek card has no MAC address.");
		return false;
	}
	if(!gRings.Allocate())
	{
		return false;
	}
	StartPhy();
	(void)StopAndReset();
	Configure();

	pDevice->sName = gVersion->sName;
	memcpy(pDevice->uMac, gMac, sizeof(gMac));
	pDevice->uIrq = PCI::Irq(pPci);
	pDevice->EnableInterrupts = RTL8125EnableInterrupts;
	pDevice->DisableInterrupts = RTL8125DisableInterrupts;
	pDevice->Acknowledge = RTL8125Acknowledge;
	pDevice->Send = RTL8125Send;
	pDevice->Receive = RTL8125Receive;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
