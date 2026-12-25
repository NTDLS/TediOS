////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _I217_CPP_
#define _I217_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Intel I217, I218 and I219, the network cards with 1 Gbit/s that are a part of Intel's chipsets since 2013. The numbers of
        the versions, like I219-LM (12), belong to generations of chipsets. See Intel.h for the registers and the rings.

    The card has two halves. The MAC is in the chipset, and the PHY, which drives the cable, is a chip of its own. That makes
        the start long:

        - The management engine of the chipset (ME) can use the PHY too, so each access to it needs a flag. The ME can also forbid
          to reset it. See TakePhy() and IsPhyBlocked().
        - The two halves are connected in one of two ways, a fast one that is like PCI Express, and a slow one (SMBus) for while
          the PC sleeps. What ran before us can have left them in different ways. See WakePhy().
        - Settings for the PHY are in the flash memory of the BIOS. The card does not always load them, so the driver does. This
          file only ever reads the flash memory. See LoadSettings().
        - The connection of the two needs settings that depend on the speed of the link. See LinkChanged().

    The names of registers that Intel does not explain are those of the drivers that it publishes for FreeBSD and Linux. What
        this driver does in which order comes from there too.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

#include "../Common/Intel.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The same as in gVersions, which says what they are.
static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Intel I217 to I219", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_PCI, { 0x8086, 0x153A } }, { DRIVERBUS_PCI, { 0x8086, 0x153B } }, { DRIVERBUS_PCI, { 0x8086, 0x155A } },
	{ DRIVERBUS_PCI, { 0x8086, 0x1559 } }, { DRIVERBUS_PCI, { 0x8086, 0x15A0 } }, { DRIVERBUS_PCI, { 0x8086, 0x15A1 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15A2 } }, { DRIVERBUS_PCI, { 0x8086, 0x15A3 } }, { DRIVERBUS_PCI, { 0x8086, 0x156F } },
	{ DRIVERBUS_PCI, { 0x8086, 0x1570 } }, { DRIVERBUS_PCI, { 0x8086, 0x15B7 } }, { DRIVERBUS_PCI, { 0x8086, 0x15B8 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15B9 } }, { DRIVERBUS_PCI, { 0x8086, 0x15D7 } }, { DRIVERBUS_PCI, { 0x8086, 0x15D8 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15E3 } }, { DRIVERBUS_PCI, { 0x8086, 0x15D6 } }, { DRIVERBUS_PCI, { 0x8086, 0x0D53 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x0D55 } }, { DRIVERBUS_PCI, { 0x8086, 0x15BD } }, { DRIVERBUS_PCI, { 0x8086, 0x15BE } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15BB } }, { DRIVERBUS_PCI, { 0x8086, 0x15BC } }, { DRIVERBUS_PCI, { 0x8086, 0x15DF } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15E0 } }, { DRIVERBUS_PCI, { 0x8086, 0x15E1 } }, { DRIVERBUS_PCI, { 0x8086, 0x15E2 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x0D4E } }, { DRIVERBUS_PCI, { 0x8086, 0x0D4F } }, { DRIVERBUS_PCI, { 0x8086, 0x0D4C } },
	{ DRIVERBUS_PCI, { 0x8086, 0x0D4D } }, { DRIVERBUS_PCI, { 0x8086, 0x15FB } }, { DRIVERBUS_PCI, { 0x8086, 0x15FC } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15F9 } }, { DRIVERBUS_PCI, { 0x8086, 0x15FA } }, { DRIVERBUS_PCI, { 0x8086, 0x15F4 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x15F5 } }, { DRIVERBUS_PCI, { 0x8086, 0x1A1E } }, { DRIVERBUS_PCI, { 0x8086, 0x1A1F } },
	{ DRIVERBUS_PCI, { 0x8086, 0x1A1C } }, { DRIVERBUS_PCI, { 0x8086, 0x1A1D } }, { DRIVERBUS_PCI, { 0x8086, 0x550C } },
	{ DRIVERBUS_PCI, { 0x8086, 0x550D } }, { DRIVERBUS_PCI, { 0x8086, 0x0DC7 } }, { DRIVERBUS_PCI, { 0x8086, 0x0DC8 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x0DC5 } }, { DRIVERBUS_PCI, { 0x8086, 0x0DC6 } }, { DRIVERBUS_PCI, { 0x8086, 0x550A } },
	{ DRIVERBUS_PCI, { 0x8086, 0x550B } }, { DRIVERBUS_PCI, { 0x8086, 0x550E } }, { DRIVERBUS_PCI, { 0x8086, 0x550F } },
	{ DRIVERBUS_PCI, { 0x8086, 0x5510 } }, { DRIVERBUS_PCI, { 0x8086, 0x5511 } }, { DRIVERBUS_PCI, { 0x8086, 0x57A0 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x57A1 } }, { DRIVERBUS_PCI, { 0x8086, 0x57B3 } }, { DRIVERBUS_PCI, { 0x8086, 0x57B4 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x57B5 } }, { DRIVERBUS_PCI, { 0x8086, 0x57B6 } }, { DRIVERBUS_PCI, { 0x8086, 0x57B7 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x57B8 } }, { DRIVERBUS_PCI, { 0x8086, 0x57B9 } }, { DRIVERBUS_PCI, { 0x8086, 0x57BA } }
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REG_STRAP			0x000C
#define REG_FEXTNVM6		0x0010
#define REG_FEXTNVM4		0x0024
#define REG_FEXTNVM			0x0028
#define REG_KUMERAN			0x0034		//The connection between the MAC and the PHY.
#define REG_FEXTNVM3		0x003C
#define REG_ICR				0x00C0
#define REG_ITR				0x00C4
#define REG_IMS				0x00D0
#define REG_IMC				0x00D8
#define REG_FEXTNVM7		0x00E4
#define REG_LATENCY			0x00F8		//How long the card can wait for memory.
#define REG_LED				0x0E00
#define REG_PHY_FLAG		0x0F00
#define REG_SETTINGS_SIZE	0x0F08
#define REG_PHY_CTRL		0x0F10
#define REG_PCIEANACFG		0x0F18
#define REG_IOSFPC			0x0F28
#define REG_BUFFER_SPLIT	0x1000
#define REG_BUFFER_ECC		0x100C
#define REG_RDTR			0x2820
#define REG_RADV			0x282C
#define REG_BANDGAP			0x3004
#define REG_TIDV			0x3820
#define REG_TADV			0x382C
#define REG_TARC0			0x3840
#define REG_TXDCTL1			0x3928
#define REG_TARC1			0x3940
#define REG_CHECKSUMS		0x5000
#define REG_RFCTL			0x5008
#define REG_SNOOP			0x5B00
#define REG_TO_ME			0x5B50
#define REG_FIRMWARE		0x5B54
#define REG_FEXTNVM11		0x5BBC
#define REG_FEXTNVM12		0x5BC0
#define REG_FFLT_DEBUG		0x5F04
#define REG_FLASH			0xE000		//From the I219 on. Before that it has a memory range of its own.

#define CTRL_LANPHYPC_OVERRIDE	(1u << 16)	//LANPHYPC is the line that turns the PHY on and off.
#define CTRL_LANPHYPC_VALUE		(1u << 17)
#define CTRL_ECC_RESET			(1u << 19)
#define CTRL_EXT_PHY_CYCLED		(1u << 2)	//The PHY was off and on again.
#define CTRL_EXT_POWER_GATING	(1u << 3)
#define CTRL_EXT_FORCE_SMBUS	(1u << 11)
#define CTRL_EXT_NO_REORDER		(1u << 17)
#define CTRL_EXT_PHY_SLEEP		(1u << 20)
#define CTRL_EXT_22				(1u << 22)
#define STATUS_PHY_LOADED		(1u << 9)
#define STATUS_PHY_RESET		(1u << 10)
#define PHY_FLAG_OURS			(1u << 5)
#define PHY_FLAG_GATE			(1u << 7)	//The MAC does not set the PHY by itself.
#define FIRMWARE_PHY_RESET_OK	(1u << 6)
#define FIRMWARE_ULP_DONE		(1u << 10)
#define FIRMWARE_ACTIVE			(1u << 15)	//There is an ME that uses the card.
#define TO_ME_ULP				(1u << 11)	//ULP, "ultra low power", is how the PHY sleeps.
#define TO_ME_ENFORCE			(1u << 12)
#define FEXTNVM_SET_PHY			(1u << 27)	//The driver has to set the PHY.
#define FEXTNVM11_NO_MULR_FIX	(1u << 13)
#define CONFIG_RING_STATUS		0xE4		//In the PCI configuration.
#define RING_STATUS_FLUSH		0x0100

#define INT_ECC_ERROR		(1u << 22)
#define INT_WANTED			(INT_RX | INT_RX_FULL | INT_RX_LOW | INT_LINK | INT_ECC_ERROR)

#define TXDCTL_MASK			((63u << 16) | 63u)
#define TXDCTL_SETTINGS		((1u << 24) | (1u << 22) | (1u << 16) | 31u)
#define BUFFER_SPLIT		26			//KB for received frames, the rest is for sending.

//Registers of the PHY. The upper part is the page.
#define PHY(uPage, uRegister)	(((uPage) << 5) | (uRegister))
#define PHY_CONFIG			PHY(0, 22)
#define PHY_CONTROL_2		PHY(0, 18)
#define PHY_EMI_ADDRESS		PHY(0, 16)
#define PHY_EMI_DATA		PHY(0, 17)
#define PHY_PAGE			0x1F
#define PHY_OEM_BITS		PHY(768, 25)
#define PHY_SMB_ADDRESS		PHY(768, 26)
#define PHY_LED				PHY(768, 30)
#define PHY_PORT_CONFIG		PHY(769, 17)
#define PHY_SMB_CONTROL		PHY(769, 23)
#define PHY_PM_CONTROL		PHY(770, 17)
#define PHY_INBAND_CONTROL	PHY(770, 18)
#define PHY_TIMEOUTS		PHY(770, 21)
#define PHY_LPI_CONTROL		PHY(772, 20)
#define PHY_PLL_GATE		PHY(772, 28)
#define PHY_POINTER_GAP		PHY(776, 20)
#define PHY_ULP_CONFIG		PHY(779, 16)

#define EMI_RX_CONFIG		0xB20C
#define ULP_CONFIG_START	0x0001
#define ULP_CONFIG_BITS		0x1D74		//All that let the PHY sleep, or wake in the slow way.
#define KUMERAN_READ		(1u << 21)
#define KUMERAN_K1			0x07		//K1 is how the connection sleeps between frames.
#define KUMERAN_K1_ENABLE	0x0002
#define KUMERAN_K0S			0x1E

//The registers for the flash memory of the BIOS.
#define FLASH_REGION		0x00
#define FLASH_STATUS		0x04
#define FLASH_CONTROL		0x06
#define FLASH_ADDRESS		0x08
#define FLASH_DATA			0x10
#define FLASH_STATUS_DONE	0x0001
#define FLASH_STATUS_ERRORS	0x0006
#define FLASH_STATUS_BUSY	0x0020
#define FLASH_STATUS_VALID	0x4000
#define FLASH_CONTROL_GO	0x0001
#define FLASH_CONTROL_CYCLE	0x0306		//What it does and with how many bytes. 0 is reading one.
#define FLASH_SIGNATURE		0x13		//The word that says if a copy of the settings is valid.
#define NVM_WORDS			2048

#define MULTICAST_REGISTERS	32
#define MAX_LOGS			10			//Of errors, which could come all the time.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The generations of chipsets that differ for us, the oldest first.
enum FAMILY {
	FAMILY_LPT,		//I217 and I218, 8 and 9 Series.
	FAMILY_SPT,		//I219, 100 and 200 Series.
	FAMILY_CNP,		//300 and 400 Series, and the first of the mobile ones.
	FAMILY_TGP,		//500 Series.
	FAMILY_ADP,		//600 and 700 Series.
	FAMILY_MTP,		//Core Ultra.
	FAMILY_PTP
};

struct VERSION {
	ushort uDeviceId;
	byte uFamily;		//A FAMILY.
	byte uFlags;
};

#define NO_ULP			1	//The PHY can not sleep that deeply.
#define K1_TROUBLE		2	//See LinkChanged().

static const VERSION gVersions[] = {
	//I217.
	{ 0x153A, FAMILY_LPT, NO_ULP }, { 0x153B, FAMILY_LPT, NO_ULP },
	//I218.
	{ 0x155A, FAMILY_LPT, K1_TROUBLE }, { 0x1559, FAMILY_LPT, K1_TROUBLE }, { 0x15A0, FAMILY_LPT, NO_ULP },
	{ 0x15A1, FAMILY_LPT, NO_ULP }, { 0x15A2, FAMILY_LPT, K1_TROUBLE }, { 0x15A3, FAMILY_LPT, K1_TROUBLE },
	//I219, all others. The numbers are those of the names.
	{ 0x156F, FAMILY_SPT, 0 }, { 0x1570, FAMILY_SPT, 0 }, { 0x15B7, FAMILY_SPT, 0 }, { 0x15B8, FAMILY_SPT, 0 },	//1 and 2.
	{ 0x15B9, FAMILY_SPT, 0 }, { 0x15D7, FAMILY_SPT, 0 }, { 0x15D8, FAMILY_SPT, 0 },							//3 and 4.
	{ 0x15E3, FAMILY_SPT, 0 }, { 0x15D6, FAMILY_SPT, 0 }, { 0x0D53, FAMILY_SPT, 0 }, { 0x0D55, FAMILY_SPT, 0 },	//5 and 12.
	{ 0x15BD, FAMILY_CNP, 0 }, { 0x15BE, FAMILY_CNP, 0 }, { 0x15BB, FAMILY_CNP, 0 }, { 0x15BC, FAMILY_CNP, 0 },	//6 and 7.
	{ 0x15DF, FAMILY_CNP, 0 }, { 0x15E0, FAMILY_CNP, 0 }, { 0x15E1, FAMILY_CNP, 0 }, { 0x15E2, FAMILY_CNP, 0 },	//8 and 9.
	{ 0x0D4E, FAMILY_CNP, 0 }, { 0x0D4F, FAMILY_CNP, 0 }, { 0x0D4C, FAMILY_CNP, 0 }, { 0x0D4D, FAMILY_CNP, 0 },	//10 and 11.
	{ 0x15FB, FAMILY_TGP, 0 }, { 0x15FC, FAMILY_TGP, 0 }, { 0x15F9, FAMILY_TGP, 0 }, { 0x15FA, FAMILY_TGP, 0 },	//13 and 14.
	{ 0x15F4, FAMILY_TGP, 0 }, { 0x15F5, FAMILY_TGP, 0 },														//15.
	{ 0x1A1E, FAMILY_ADP, 0 }, { 0x1A1F, FAMILY_ADP, 0 }, { 0x1A1C, FAMILY_ADP, 0 }, { 0x1A1D, FAMILY_ADP, 0 },	//16 and 17.
	{ 0x550C, FAMILY_ADP, 0 }, { 0x550D, FAMILY_ADP, 0 }, { 0x0DC7, FAMILY_ADP, 0 }, { 0x0DC8, FAMILY_ADP, 0 },	//19 and 22.
	{ 0x0DC5, FAMILY_ADP, 0 }, { 0x0DC6, FAMILY_ADP, 0 },														//23.
	{ 0x550A, FAMILY_MTP, 0 }, { 0x550B, FAMILY_MTP, 0 }, { 0x550E, FAMILY_MTP, 0 }, { 0x550F, FAMILY_MTP, 0 },	//18 and 20.
	{ 0x5510, FAMILY_MTP, 0 }, { 0x5511, FAMILY_MTP, 0 }, { 0x57A0, FAMILY_MTP, 0 }, { 0x57A1, FAMILY_MTP, 0 },	//21 and 24.
	{ 0x57B3, FAMILY_PTP, 0 }, { 0x57B4, FAMILY_PTP, 0 }, { 0x57B5, FAMILY_PTP, 0 }, { 0x57B6, FAMILY_PTP, 0 },	//25 and 26.
	{ 0x57B7, FAMILY_PTP, 0 }, { 0x57B8, FAMILY_PTP, 0 }, { 0x57B9, FAMILY_PTP, 0 }, { 0x57BA, FAMILY_PTP, 0 }	//27 and 29.
};

#define VERSIONS		(sizeof(gVersions) / sizeof(gVersions[0]))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static IntelCard gCard;
static PCIDEVICE gPci;
static const VERSION *gVersion;
static byte gMac[6];
static volatile byte *gFlash;	//NULL if its registers are not available.
static uint gFlashBase;			//Bytes, where the part for the network card starts.
static uint gFlashBank;			//Words of each of its two copies.
static uint gPhyId;
static uint gLink;				//The bits of STATUS_LINK_BITS when they last changed.
static uint gErrors;

static const ushort gPages[] = { 0x0000, 0x1000, 0x2000, 0x3000, 0x5000, 0xFFFF };
static const ushort gPagesI219[] = { 0x0000, 0x1000, 0x2000, 0x3000, 0x5000, REG_FLASH, 0xFFFF };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Waits until the ME does not use the PHY, and keeps it away until ReleasePhy().
static bool TakePhy(void)
{
	if(!gCard.WaitBits(REG_PHY_FLAG, PHY_FLAG_OURS, false, 100))
	{
		return false;
	}
	gCard.Set(REG_PHY_FLAG, PHY_FLAG_OURS); //Reads as set when the ME does not use the PHY anymore.
	if(!gCard.WaitBits(REG_PHY_FLAG, PHY_FLAG_OURS, true, 1000))
	{
		gCard.Clear(REG_PHY_FLAG, PHY_FLAG_OURS);
		return false;
	}
	return true;
}

static void ReleasePhy(void)
{
	gCard.Clear(REG_PHY_FLAG, PHY_FLAG_OURS);
}

//Does the ME forbid to reset the PHY? It can need a moment to decide.
static bool IsPhyBlocked(void)
{
	return !gCard.WaitBits(REG_FIRMWARE, FIRMWARE_PHY_RESET_OK, true, 300);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The functions from here to WritePhyBits() are for between TakePhy() and ReleasePhy().

//Selects the page of a register if it needs that, and returns the address of the PHY that has it.
static bool SelectPage(uint uPhyRegister, uint *pAddress)
{
	const uint uPage = uPhyRegister >> 5;
	*pAddress = (uPage >= 768) ? 1 : 2;
	if((uPhyRegister & 31) <= 15)
	{
		return true; //These are the same in all pages.
	}
	return gCard.WritePhy(1, PHY_PAGE, (uPage == 768) ? 0 : uPage << 5);
}

//From FAMILY_MTP on an access can fail while the clocks of the two halves are not the same yet.
static bool ReadPhy(uint uPhyRegister, ushort *pOut)
{
	for(uint uTry = 0;; uTry++)
	{
		uint uAddress;
		if(SelectPage(uPhyRegister, &uAddress) && gCard.ReadPhy(uAddress, uPhyRegister & 31, pOut))
		{
			return true;
		}
		if(gVersion->uFamily < FAMILY_MTP || uTry == 2)
		{
			*pOut = 0;
			return false;
		}
		Delay(10);
	}
}

static bool WritePhy(uint uPhyRegister, ushort uValue)
{
	for(uint uTry = 0;; uTry++)
	{
		uint uAddress;
		if(SelectPage(uPhyRegister, &uAddress) && gCard.WritePhy(uAddress, uPhyRegister & 31, uValue))
		{
			return true;
		}
		if(gVersion->uFamily < FAMILY_MTP || uTry == 2)
		{
			return false;
		}
		Delay(10);
	}
}

//Clears the bits of uMask, and then sets uBits. Does nothing if the register can not be read.
static bool ChangePhy(uint uPhyRegister, ushort uMask, ushort uBits)
{
	ushort uValue;
	return ReadPhy(uPhyRegister, &uValue) && WritePhy(uPhyRegister, (uValue & ~uMask) | uBits);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Registers of the connection between the MAC and the PHY, also between TakePhy() and ReleasePhy().
static ushort ReadKumeran(uint uRegister)
{
	gCard.Write(REG_KUMERAN, (uRegister << 16) | KUMERAN_READ);
	(void)gCard.Read(REG_STATUS);
	gCard.Pause(2);
	return gCard.Read(REG_KUMERAN) & 0xFFFF;
}

static void WriteKumeran(uint uRegister, ushort uValue)
{
	gCard.Write(REG_KUMERAN, (uRegister << 16) | uValue);
	(void)gCard.Read(REG_STATUS);
	gCard.Pause(2);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ushort FlashStatus(void)
{
	return *(volatile uint *)(gFlash + FLASH_STATUS) & 0xFFFF;
}

//The I219 only allows access to 32 bits at once. There, writing 0 to the other half changes nothing.
static void WriteFlashStatus(ushort uValue)
{
	if(gVersion->uFamily >= FAMILY_SPT)
	{
		*(volatile uint *)(gFlash + FLASH_STATUS) = uValue;
	}
	else{
		*(volatile ushort *)(gFlash + FLASH_STATUS) = uValue;
	}
}

static void WriteFlashControl(ushort uValue)
{
	if(gVersion->uFamily >= FAMILY_SPT)
	{
		*(volatile uint *)(gFlash + FLASH_STATUS) = (uint)uValue << 16;
	}
	else{
		*(volatile ushort *)(gFlash + FLASH_CONTROL) = uValue;
	}
}

//Waits until these bits are set, or clear. The flash memory needs a few microseconds, or longer if the BIOS uses it.
static bool WaitFlash(ushort uBits, bool bSet)
{
	const ui64 uStart = GetMicroseconds();
	while((FlashStatus() & uBits) != (bSet ? uBits : 0))
	{
		if(GetMicroseconds() - uStart > 100000)
		{
			return false;
		}
	}
	return true;
}

//Reads a word of the part for the network card.
static bool ReadFlash(uint uWord, ushort *pOut)
{
	const bool bI219 = (gVersion->uFamily >= FAMILY_SPT);	//Reads 4 bytes, and the others 2.
	for(uint uTry = 0; uTry < 10; uTry++)
	{
		const ushort uStatus = FlashStatus();
		if(!(uStatus & FLASH_STATUS_VALID))
		{
			return false;
		}
		WriteFlashStatus(uStatus | FLASH_STATUS_ERRORS); //Writing 1 clears these.
		if(!WaitFlash(FLASH_STATUS_BUSY, false))
		{
			return false;
		}
		WriteFlashStatus(FlashStatus() | FLASH_STATUS_DONE);

		const ushort uControl = ((*(volatile uint *)(gFlash + FLASH_STATUS) >> 16) & ~(FLASH_CONTROL_CYCLE | FLASH_CONTROL_GO))
			| ((bI219 ? 3 : 1) << 8);
		WriteFlashControl(uControl);
		*(volatile uint *)(gFlash + FLASH_ADDRESS) = gFlashBase + (bI219 ? uWord & ~1u : uWord) * 2;
		WriteFlashControl(uControl | FLASH_CONTROL_GO);
		if(!WaitFlash(FLASH_STATUS_DONE, true))
		{
			return false;
		}
		if(!(FlashStatus() & FLASH_STATUS_ERRORS))
		{
			const uint uData = *(volatile uint *)(gFlash + FLASH_DATA);
			*pOut = (bI219 && (uWord & 1)) ? uData >> 16 : uData & 0xFFFF;
			return true;
		}
	}
	return false;
}

//Finds the registers, and where the two copies of the settings are.
static void FindFlash(void)
{
	uint uBytes;
	if(gVersion->uFamily >= FAMILY_SPT)
	{
		gFlash = (volatile byte *)RegistersToPointer(PCI::MemoryBase(&gPci) + REG_FLASH);
		gFlashBase = 0;
		uBytes = (((gCard.Read(REG_STRAP) >> 1) & 31) + 1) * 4096;
	}
	else{
		const uint uBar = gPci.uBars[1];
		if(!(uBar & ~15u) || (uBar & 7) || (gPci.uBars[0] & 7) || !Paging_MapRegisters(uBar & ~15u))
		{
			return; //Not a memory range of 32 bits.
		}
		gFlash = (volatile byte *)RegistersToPointer(uBar & ~15u);
		const uint uRegion = *(volatile uint *)(gFlash + FLASH_REGION); //The first and the last sector of 4 KB.
		gFlashBase = (uRegion & 0x1FFF) * 4096;
		uBytes = (((uRegion >> 16) & 0x1FFF) + 1) * 4096 - gFlashBase;
	}
	gFlashBank = uBytes / 4;
}

//Where the valid copy of the settings starts, in words. False if there is none.
static bool FindSettings(uint *pBank)
{
	for(uint uCopy = 0; gFlash && uCopy < 2; uCopy++)
	{
		ushort uSignature;
		if(!ReadFlash(uCopy * gFlashBank + FLASH_SIGNATURE, &uSignature))
		{
			return false;
		}
		if((uSignature & 0xC000) == 0x8000)
		{
			*pBank = uCopy * gFlashBank;
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The address and the speed of the slow connection to the PHY.
static void SetSmbAddress(void)
{
	const uint uStrap = gCard.Read(REG_STRAP);
	const uint uSpeed = (uStrap >> 12) & 3;
	ushort uBits = ((uStrap >> 17) & 0x7F) | 0x0280; //Valid, and with checksums.
	ushort uMask = 0x007F;
	if(uSpeed)
	{
		uMask |= 0x1100;
		uBits |= (((uSpeed - 1) & 1) << 8) | (((uSpeed - 1) & 2) << 11);
	}
	(void)ChangePhy(PHY_SMB_ADDRESS, uMask, uBits);
}

//Writes the settings from the flash memory to the PHY, after each reset of it.
static void LoadSettings(void)
{
	if(!(gCard.Read(REG_FEXTNVM) & FEXTNVM_SET_PHY))
	{
		return; //The card does it.
	}
	const uint uCount = (gCard.Read(REG_SETTINGS_SIZE) >> 16) & 0xFF;
	const uint uFirst = ((gCard.Read(REG_PHY_FLAG) >> 16) & 0x0FFF) * 2;
	uint uBank = 0;
	if(uCount)
	{
		SetSmbAddress();
		(void)WritePhy(PHY_LED, gCard.Read(REG_LED) & 0xFFFF);
	}
	if(uCount && FindSettings(&uBank))
	{
		uint uPage = 0;
		for(uint uEntry = 0; uEntry < uCount && uFirst + uEntry * 2 + 1 < NVM_WORDS; uEntry++)
		{
			ushort uValue;
			ushort uRegister;
			if(!ReadFlash(uBank + uFirst + uEntry * 2, &uValue) || !ReadFlash(uBank + uFirst + uEntry * 2 + 1, &uRegister))
			{
				break;
			}
			if(uRegister == PHY_PAGE)
			{
				uPage = uValue; //For the ones after it. Already shifted.
			}
			else if(!WritePhy(uPage | (uRegister & 31), uValue))
			{
				break;
			}
		}
	}

	//If the BIOS wants 1 Gbit/s or not, and if a low speed is preferred.
	const uint uWanted = gCard.Read(REG_PHY_CTRL);
	(void)ChangePhy(PHY_OEM_BITS, 0x0044, ((uWanted & 0x40) ? 0x40 : 0) | ((uWanted & 0x02) ? 0x04 : 0) | (IsPhyBlocked() ? 0 : 0x0400));
}

//Waits until the PHY works after a reset, and sets it.
static void SetPhy(void)
{
	Delay(10);
	(void)gCard.WaitBits(REG_STATUS, STATUS_PHY_LOADED, true, 150);
	gCard.Clear(REG_STATUS, STATUS_PHY_LOADED);
	if(gCard.Read(REG_STATUS) & STATUS_PHY_RESET)
	{
		gCard.Clear(REG_STATUS, STATUS_PHY_RESET);
	}
	if(IsPhyBlocked())
	{
		return;
	}
	Delay(10);
	if(TakePhy())
	{
		(void)ChangePhy(PHY_PORT_CONFIG, 0x0010, 0); //Does not wake the PC anymore.
		LoadSettings();
		ReleasePhy();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Resets the PHY, if the ME allows it.
static bool ResetPhy(void)
{
	if(IsPhyBlocked())
	{
		return true;
	}
	if(!TakePhy())
	{
		return false;
	}
	const uint uControl = gCard.Read(REG_CTRL);
	gCard.Write(REG_CTRL, uControl | CTRL_PHY_RESET);
	(void)gCard.Read(REG_STATUS);
	gCard.Pause(100);
	gCard.Write(REG_CTRL, uControl);
	(void)gCard.Read(REG_STATUS);
	gCard.Pause(150);
	ReleasePhy();
	SetPhy();
	return true;
}

//Turns the PHY off and on again, which also brings it back to the fast connection.
static void CyclePhy(void)
{
	gCard.Change(REG_FEXTNVM3, 3u << 26, 2u << 26); //50 ms for the MAC to set the PHY.
	gCard.Change(REG_CTRL, CTRL_LANPHYPC_VALUE, CTRL_LANPHYPC_OVERRIDE);
	(void)gCard.Read(REG_STATUS);
	Delay(1);
	gCard.Clear(REG_CTRL, CTRL_LANPHYPC_OVERRIDE);
	(void)gCard.Read(REG_STATUS);
	Delay(5);
	(void)gCard.WaitBits(REG_CTRL_EXT, CTRL_EXT_PHY_CYCLED, true, 100);
	Delay(30);
}

//Both halves use the fast connection, if there is no ME that decides that.
static void UseFastConnection(void)
{
	if(!(gCard.Read(REG_FIRMWARE) & FIRMWARE_ACTIVE))
	{
		(void)ChangePhy(PHY_SMB_CONTROL, 0x0001, 0);
		gCard.Clear(REG_CTRL_EXT, CTRL_EXT_FORCE_SMBUS);
	}
}

//Does the PHY answer on the connection that the MAC uses?
static bool IsPhyThere(void)
{
	for(uint uTry = 0; uTry < 2; uTry++)
	{
		ushort uHigh;
		ushort uLow;
		if(ReadPhy(PHY_ID_1, &uHigh) && uHigh != 0xFFFF && ReadPhy(PHY_ID_2, &uLow) && uLow != 0xFFFF && (uHigh || uLow))
		{
			gPhyId = ((uint)uHigh << 16) | uLow;
			UseFastConnection();
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Ends the deep sleep of the PHY that the I218 and I219 have. Nobody can tell if it sleeps, so this always does it.
static void EndPhySleep(void)
{
	if(gVersion->uFlags & NO_ULP)
	{
		return;
	}
	if(gCard.Read(REG_FIRMWARE) & FIRMWARE_ACTIVE) //The ME has to do it.
	{
		gCard.Change(REG_TO_ME, TO_ME_ULP, TO_ME_ENFORCE);
		if(gCard.WaitBits(REG_FIRMWARE, FIRMWARE_ULP_DONE, false, 2500))
		{
			gCard.Clear(REG_TO_ME, TO_ME_ENFORCE);
		}
		return;
	}
	if(!TakePhy())
	{
		return;
	}
	CyclePhy();
	ushort uValue;
	bool bFound = (ReadPhy(PHY_SMB_CONTROL, &uValue) && uValue != 0xFFFF);
	if(!bFound) //It can still use the slow connection.
	{
		gCard.Set(REG_CTRL_EXT, CTRL_EXT_FORCE_SMBUS);
		Delay(50);
		bFound = (ReadPhy(PHY_SMB_CONTROL, &uValue) && uValue != 0xFFFF);
	}
	if(bFound)
	{
		(void)WritePhy(PHY_SMB_CONTROL, uValue & ~0x0001);
		gCard.Clear(REG_CTRL_EXT, CTRL_EXT_FORCE_SMBUS);
		if(ChangePhy(PHY_PM_CONTROL, 0, 0x4000) //K1 was off while it slept.
			&& ChangePhy(PHY_ULP_CONFIG, ULP_CONFIG_BITS, 0))
		{
			(void)ChangePhy(PHY_ULP_CONFIG, 0, ULP_CONFIG_START);
			gCard.Clear(REG_FEXTNVM7, 1u << 5);
		}
	}
	ReleasePhy();
	(void)ResetPhy();
	Delay(50);
}

//Gives the connection more time to wake, from FAMILY_MTP on.
static void SetWakeTime(void)
{
	if(gVersion->uFamily >= FAMILY_MTP)
	{
		gCard.Change(REG_FEXTNVM12, 3u << 22, 2u << 22);
		Delay(1);
		(void)ChangePhy(PHY_TIMEOUTS, 0x0FC0, 0x0F00);
	}
}

//Makes the PHY answer, whatever state it is in. Returns false if it does not.
static bool WakePhy(void)
{
	gCard.Set(REG_PHY_FLAG, PHY_FLAG_GATE);
	EndPhySleep();
	if(!TakePhy())
	{
		return false;
	}
	SetWakeTime();
	bool bThere = IsPhyThere();
	if(!bThere)
	{
		gCard.Set(REG_CTRL_EXT, CTRL_EXT_FORCE_SMBUS);
		Delay(50); //Until the MAC has given up what it tried before.
		bThere = IsPhyThere();
	}
	if(!bThere && !IsPhyBlocked())
	{
		CyclePhy();
		bThere = IsPhyThere();
		if(!bThere)
		{
			gCard.Clear(REG_CTRL_EXT, CTRL_EXT_FORCE_SMBUS); //It uses the fast connection now.
			bThere = IsPhyThere();
		}
	}
	ReleasePhy();
	if(!bThere || !ResetPhy())
	{
		return false;
	}
	if(TakePhy())
	{
		SetWakeTime();
		ReleasePhy();
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The I219 can stop forever in a reset if there are descriptors that it has fetched but not used. This makes it use them.
static void FlushRings(void)
{
	if(gVersion->uFamily < FAMILY_SPT)
	{
		return;
	}
	gCard.Set(REG_FEXTNVM11, FEXTNVM11_NO_MULR_FIX);
	if(!(PCI::Read(&gPci, CONFIG_RING_STATUS) & RING_STATUS_FLUSH) || !gCard.Read(REG_TDLEN))
	{
		return;
	}
	gCard.Set(REG_TCTL, TCTL_ENABLE);
	gCard.SendNothing();
	gCard.Pause(250);
	if(PCI::Read(&gPci, CONFIG_RING_STATUS) & RING_STATUS_FLUSH) //It was the ring for receiving.
	{
		gCard.Clear(REG_RCTL, RCTL_ENABLE);
		(void)gCard.Read(REG_STATUS);
		gCard.Pause(150);
		gCard.Change(REG_RXDCTL, 0x3FFF, (1u << 24) | (1u << 8) | 31);
		gCard.Set(REG_RCTL, RCTL_ENABLE);
		(void)gCard.Read(REG_STATUS);
		gCard.Pause(150);
		gCard.Clear(REG_RCTL, RCTL_ENABLE);
	}
}

//Resets the MAC, and the PHY with it if that is allowed. Returns false if the PHY can not be used for it.
static bool Reset(void)
{
	gCard.Write(REG_IMC, 0xFFFFFFFFu);
	gCard.Stop();
	const bool bResetPhy = !IsPhyBlocked();
	const bool bTaken = TakePhy(); //The reset also gives it back.
	//The access to the flag has to end before the reset, or the PC can stop. Reading the PCI configuration takes long enough, and to use
	//	the value makes the processor wait for it. This register can not be changed.
	gCard.Write(REG_STRAP, PCI::Read(&gPci, 0x00));
	gCard.Set(REG_CTRL, CTRL_RESET | (bResetPhy ? CTRL_PHY_RESET : 0));
	Delay(20); //Any access to the card in this time can stop the PC.
	gCard.Write(REG_STRAP, PCI::Read(&gPci, 0x00));
	if(bResetPhy)
	{
		SetPhy();
	}
	gCard.Write(REG_IMC, 0xFFFFFFFFu);
	gCard.Write(REG_ICR, gCard.Read(REG_ICR)); //Nothing from before, reading does not always clear it.
	gCard.Set(REG_BANDGAP, 5u << 16);
	if(gVersion->uFamily >= FAMILY_PTP)
	{
		gCard.Clear(REG_CTRL_EXT, CTRL_EXT_POWER_GATING);
	}
	return bTaken;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Lets the PHY agree with the other side about the speed. That takes a few seconds, which nobody waits for.
static bool StartPhy(void)
{
	ushort uControl = 0;
	if(!TakePhy())
	{
		return false;
	}
	SetWakeTime();
	const bool bDone = ChangePhy(PHY_CONFIG, 0, 0x8C00)		//A lower speed if the cable is too bad for a high one.
		&& ChangePhy(PHY_CONTROL_2, 0x0600, 0x0400)			//Any cable, crossed or not.
		&& ChangePhy(PHY_LPI_CONTROL, 0x6000, 0)			//No Energy Efficient Ethernet.
		&& WritePhy(PHY_ADVERTISE, ADVERTISE_10_100)
		&& ChangePhy(PHY_ADVERTISE_1000, ADVERTISE_1000_HALF, ADVERTISE_1000_FULL)
		&& ReadPhy(PHY_CONTROL, &uControl)
		&& WritePhy(PHY_CONTROL, (uControl & ~CONTROL_POWER_DOWN) | CONTROL_NEGOTIATE | CONTROL_RESTART);
	ReleasePhy();
	return bDone;
}

//Sets everything after Reset(), with empty rings. Interrupts stay off until EnableInterrupts().
static bool Configure(void)
{
	gCard.Set(REG_CTRL_EXT, CTRL_EXT_DRIVER | CTRL_EXT_22 | CTRL_EXT_PHY_SLEEP | CTRL_EXT_NO_REORDER);
	gCard.Write(REG_WUC, 0);
	gCard.Write(REG_BUFFER_SPLIT, BUFFER_SPLIT);
	gCard.Set(REG_TARC0, (1u << 23) | (1u << 24) | (1u << 26) | (1u << 27));
	gCard.Change(REG_TARC1, 1u << 28, ((gCard.Read(REG_TCTL) & (1u << 28)) ? 0 : (1u << 28)) | (1u << 24) | (1u << 26) | (1u << 30));
	gCard.Change(REG_RFCTL, 0, (3u << 6) | (1u << 15));		//The kind of descriptors that Intel.cpp uses.
	gCard.Set(REG_BUFFER_ECC, 1u << 16);
	gCard.SetFilter(gMac, MULTICAST_REGISTERS);
	gCard.Change(REG_CTRL, CTRL_FORCE_SPEED | CTRL_FORCE_DUPLEX | CTRL_RX_PAUSE | CTRL_TX_PAUSE, CTRL_SLU | CTRL_ECC_RESET);
	const bool bDone = StartPhy();

	gCard.Change(REG_TXDCTL, TXDCTL_MASK, TXDCTL_SETTINGS);
	gCard.Change(REG_TXDCTL1, TXDCTL_MASK, TXDCTL_SETTINGS);
	gCard.Clear(REG_SNOOP, 0x3F);		//The caches of the processor see what the card writes.
	if(gVersion->uFamily >= FAMILY_TGP)
	{
		gCard.Set(REG_FFLT_DEBUG, 1u << 12);	//Else it loses frames while a clock sleeps.
	}
	if(gVersion->uFamily == FAMILY_SPT)
	{
		gCard.Set(REG_IOSFPC, 1u << 16);		//Else it can send wrong data, or stop.
		gCard.Change(REG_TARC0, 3u << 28, 2u << 28);
	}
	gCard.Write(REG_ITR, 0);			//Interrupts do not wait.
	gCard.Write(REG_RDTR, 0);
	gCard.Write(REG_RADV, 0);
	gCard.Write(REG_TIDV, 0);
	gCard.Write(REG_TADV, 0);
	gCard.Write(REG_CHECKSUMS, 0);

	gCard.StartRings();
	gCard.Change(REG_TCTL, TCTL_COLLISIONS, TCTL_SETTINGS);
	gCard.Write(REG_RCTL, RCTL_ENABLE | RCTL_BROADCAST | RCTL_STRIP_CRC);
	gCard.StartRx();
	gLink = 0xFFFFFFFFu; //Not known.
	return bDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For the I218 of notebooks: the connection to the PHY can stop when it sleeps between frames, if the clock is turned off then.
static void AvoidK1Trouble(uint uLink)
{
	uint uValue = gCard.Read(REG_FEXTNVM6);
	if((uLink & STATUS_LINK) && (uLink & STATUS_SPEED_1000))
	{
		const ushort uConfig = ReadKumeran(KUMERAN_K1);
		WriteKumeran(KUMERAN_K1, uConfig & ~KUMERAN_K1_ENABLE);
		gCard.Pause(10);
		gCard.Write(REG_FEXTNVM6, uValue | (1u << 8));
		WriteKumeran(KUMERAN_K1, uConfig);
		return;
	}
	uValue &= ~(1u << 8);
	const bool b100Full = (uLink & STATUS_SPEED_100) && (uLink & STATUS_FULL_DUPLEX);
	if((gPhyId & 15) <= 5 && (uLink & STATUS_LINK) && !b100Full)
	{
		//How long the PHY tries to tell the state of the link, in units of 10 microseconds.
		(void)ChangePhy(PHY_INBAND_CONTROL, 0x3F00, ((uLink & STATUS_SPEED_100) ? 5 : 50) << 8);
		uValue = (uLink & STATUS_SPEED_100) ? uValue & ~(1u << 9) : uValue | (1u << 9);
	}
	gCard.Write(REG_FEXTNVM6, uValue);
}

//Sets the PHY and its connection for the speed of the link. Returns false if the PHY could not be used, to try it again later.
static bool LinkChanged(uint uLink)
{
	const uint uFamily = gVersion->uFamily;
	const bool bLink = (uLink & STATUS_LINK) != 0;
	const bool b1000 = (uLink & STATUS_SPEED_1000) != 0;
	const bool bFull = (uLink & STATUS_FULL_DUPLEX) != 0;
	if(!TakePhy())
	{
		return false;
	}
	bool bDone = true;
	if(bLink)
	{
		const bool b10Half = (!b1000 && !(uLink & STATUS_SPEED_100) && !bFull);
		uint uGap = 8;
		if(b10Half)
		{
			uGap = 0xFF; //Else there are far too many collisions.
		}
		else if(uFamily >= FAMILY_SPT && bFull && !b1000)
		{
			uGap = 12;
		}
		gCard.Change(REG_TIPG, TIPG_GAP, uGap);
		bDone = WritePhy(PHY_EMI_ADDRESS, EMI_RX_CONFIG)
			&& WritePhy(PHY_EMI_DATA, b10Half ? 0 : 1)
			&& ChangePhy(PHY_PLL_GATE, 0x07FF, !b1000 ? 0x03E8 : (uFamily >= FAMILY_MTP) ? 0x01D5 : 0x00FA);
		if(b1000)
		{
			bDone = ChangePhy(PHY_PM_CONTROL, 0, 0x0200) && bDone;
		}
		if(uFamily >= FAMILY_SPT)
		{
			ushort uGapValue = 0;
			if(!b1000)
			{
				bDone = WritePhy(PHY_POINTER_GAP, 0xC023) && bDone;
			}
			else if(!ReadPhy(PHY_POINTER_GAP, &uGapValue))
			{
				bDone = false;
			}
			else if(((uGapValue >> 2) & 0x3FF) < 0x18)
			{
				bDone = WritePhy(PHY_POINTER_GAP, (uGapValue & ~(0x3FF << 2)) | (0x18 << 2)) && bDone;
			}
		}
	}
	gCard.Set(REG_FEXTNVM4, 7); //Else the I217 loses frames.
	if(gVersion->uFlags & K1_TROUBLE)
	{
		AvoidK1Trouble(uLink);
	}
	//While there is a link, the PC may not sleep so deeply that memory is slow. This asks for the fastest answer.
	gCard.Write(REG_LATENCY, (1u << 30) | (bLink ? (1u << 31) | (1u << 15) : 0));
	if(uFamily == FAMILY_SPT)
	{
		gCard.Change(REG_FEXTNVM6, 1u << 31, gCard.Read(REG_PCIEANACFG) & (1u << 31));
	}
	WriteKumeran(KUMERAN_K0S, (ReadKumeran(KUMERAN_K0S) & ~0x0070) | 0x0010);
	ReleasePhy();
	return bDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool I217Send(const byte *pFrame, uint uLength, uint uQueue)
{
	return gCard.Send(pFrame, uLength);
}

static uint I217Receive(byte *pOut, uint uQueue)
{
	return gCard.Receive(pOut);
}

//Clears the reasons for the interrupt, and looks after the card.
static void I217Acknowledge(void)
{
	const uint uReasons = gCard.Read(REG_ICR);
	if(uReasons == 0xFFFFFFFFu)
	{
		return; //It does not answer anymore.
	}
	gCard.Write(REG_ICR, uReasons); //Reading does not always clear it.

	if((uReasons & INT_ECC_ERROR) || gCard.IsStuck())
	{
		if(gErrors++ < MAX_LOGS)
		{
			Serial->Log("Network: the card stopped (%x), it starts again.", uReasons);
		}
		FlushRings();
		(void)Reset();
		(void)Configure();
	}

	const uint uLink = gCard.Read(REG_STATUS) & STATUS_LINK_BITS;
	if(uLink != gLink && LinkChanged(uLink))
	{
		gLink = uLink;
	}
}

static void I217EnableInterrupts(uint uQueue)
{
	gCard.Write(REG_IMS, INT_WANTED);
}

static void I217DisableInterrupts(uint uQueue)
{
	gCard.Write(REG_IMC, 0xFFFFFFFFu);
	(void)gCard.Read(REG_STATUS); //The card has to let go of its line before the handler ends.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool StartDriver(DRIVERSTART *pStart)
{
	NETDEVICE *pDevice = pStart->pNetwork;
	memcpy(&gPci, pStart->pPci, sizeof(gPci));
	gVersion = NULL;
	for(uint uVersion = 0; uVersion < VERSIONS; uVersion++)
	{
		if(gVersions[uVersion].uDeviceId == gPci.uDeviceId)
		{
			gVersion = &gVersions[uVersion];
		}
	}
	if(!gVersion)
	{
		return false;
	}
	if(!gCard.Map(&gPci, (gVersion->uFamily >= FAMILY_SPT) ? gPagesI219 : gPages))
	{
		Serial->Log("Network: the registers of the Intel card are at an address that TediOS can not use.");
		return false;
	}
	PCI::PowerOn(&gPci);
	PCI::Enable(&gPci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);

	gCard.Write(REG_IMC, 0xFFFFFFFFu);
	gCard.Set(REG_CTRL_EXT, CTRL_EXT_DRIVER);
	FindFlash();
	ReleasePhy(); //What ran before us can have forgotten that.
	if(!WakePhy())
	{
		Serial->Log("Network: the PHY of the Intel card does not answer.");
		return false;
	}
	if(!Reset())
	{
		Serial->Log("Network: the management engine keeps the PHY of the Intel card.");
		return false;
	}
	if(!gCard.ReadMacAddress(gMac))
	{
		Serial->Log("Network: the Intel card has no MAC address.");
		return false;
	}
	if(!gCard.Allocate(0) || !Configure())
	{
		Serial->Log("Network: the Intel card can not be set.");
		return false;
	}

	pDevice->sName = (gVersion->uFamily >= FAMILY_SPT) ? "Intel I219" : (gPci.uDeviceId <= 0x153B) ? "Intel I217" : "Intel I218";
	memcpy(pDevice->uMac, gMac, sizeof(gMac));
	pDevice->uIrq = PCI::Irq(&gPci);
	pDevice->EnableInterrupts = I217EnableInterrupts;
	pDevice->DisableInterrupts = I217DisableInterrupts;
	pDevice->Acknowledge = I217Acknowledge;
	pDevice->Send = I217Send;
	pDevice->Receive = I217Receive;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
