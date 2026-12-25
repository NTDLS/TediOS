////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _E1000_CPP_
#define _E1000_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Intel PRO/1000 cards (e1000): the 82540 and its close relatives, which QEMU, VirtualBox and Bochs emulate and many
        older systems have.

    The card reads and writes rings of descriptors in memory by itself. Its registers are memory too. It also has two I/O ports for them, one for the number of
        a register and one for its value, but those can not be used: E1000DisableInterrupts() runs in the interrupt handler, while another CPU can be
        between the two.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//82540EM, 82545EM, 82543GC, 82541 and 82547 variants: the ones with the same registers.
static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Intel PRO/1000", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_PCI, { 0x8086, 0x100E } },
	{ DRIVERBUS_PCI, { 0x8086, 0x100F } },
	{ DRIVERBUS_PCI, { 0x8086, 0x1004 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x1011 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x1026 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x1076 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x1019 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x107C } }
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REG_CTRL		0x0000
#define REG_STATUS		0x0008
#define REG_EERD		0x0014
#define REG_ICR			0x00C0
#define REG_IMS			0x00D0
#define REG_IMC			0x00D8
#define REG_RCTL		0x0100
#define REG_TCTL		0x0400
#define REG_TIPG		0x0410
#define REG_RDBAL		0x2800
#define REG_RDBAH		0x2804
#define REG_RDLEN		0x2808
#define REG_RDH			0x2810
#define REG_RDT			0x2818
#define REG_TDBAL		0x3800
#define REG_TDBAH		0x3804
#define REG_TDLEN		0x3808
#define REG_TDH			0x3810
#define REG_TDT			0x3818
#define REG_MTA			0x5200
#define REG_RAL			0x5400
#define REG_RAH			0x5404

#define CTRL_SLU		(1u << 6)		//Set link up.
#define CTRL_ASDE		(1u << 5)
#define CTRL_RESET		(1u << 26)
#define RCTL_ENABLE		(1u << 1)
#define RCTL_BROADCAST	(1u << 15)
#define RCTL_STRIP_CRC	(1u << 26)
#define TCTL_ENABLE		(1u << 1)
#define TCTL_PAD		(1u << 3)
#define RAH_VALID		(1u << 31)

#define TX_CMD_EOP		0x01
#define TX_CMD_FCS		0x02
#define TX_CMD_RS		0x08
#define DESC_DONE		0x01

#define RX_COUNT		32		//Ring sizes must make multiples of 128 bytes.
#define TX_COUNT		8
#define BUFFER_SIZE		2048	//What RCTL selects with its size bits at 0.

typedef struct _tag_E1000_Rx {
	volatile uint uAddressLow;
	volatile uint uAddressHigh;
	volatile ushort uLength;
	volatile ushort uChecksum;
	volatile byte uStatus;
	volatile byte uErrors;
	volatile ushort uSpecial;
} E1000RX;

typedef struct _tag_E1000_Tx {
	volatile uint uAddressLow;
	volatile uint uAddressHigh;
	volatile ushort uLength;
	volatile byte uCso;
	volatile byte uCommand;
	volatile byte uStatus;
	volatile byte uCss;
	volatile ushort uSpecial;
} E1000TX;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The parts of the registers that are used.
static const ushort gPages[] = { 0x0000, 0x2000, 0x3000, 0x5000, 0xFFFF };

static volatile byte *gRegisters;
static E1000RX *gRx;
static E1000TX *gTx;
static byte *gRxBuffers;
static byte *gTxBuffers;
static uint gRxNext;
static uint gTxNext;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint ReadReg(uint uRegister)
{
	return *(volatile uint *)(gRegisters + uRegister);
}

static void WriteReg(uint uRegister, uint uValue)
{
	*(volatile uint *)(gRegisters + uRegister) = uValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The 82541 and 82547 have the address and the done bit at other places than the rest.
static ushort ReadEeprom(uint uWord, bool b82541)
{
	const uint uDone = b82541 ? 0x02 : 0x10;
	WriteReg(REG_EERD, (uWord << (b82541 ? 2 : 8)) | 1);
	for(uint uTry = 0; uTry < 100000; uTry++)
	{
		const uint uValue = ReadReg(REG_EERD);
		if(uValue & uDone)
		{
			return uValue >> 16;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool E1000Send(const byte *pFrame, uint uLength, uint uQueue)
{
	E1000TX *pDesc = &gTx[gTxNext];
	if(uLength > ETH_MAX_FRAME)
	{
		return false;
	}
	//Each descriptor is given back with the done bit set, so a free one has it, or was never used.
	for(uint uTry = 0; pDesc->uCommand && !(pDesc->uStatus & DESC_DONE); uTry++)
	{
		if(uTry > 200000)
		{
			return false;
		}
		(void)ReadReg(REG_STATUS);
	}

	byte *pBuffer = gTxBuffers + gTxNext * BUFFER_SIZE;
	memcpy(pBuffer, pFrame, uLength);
	pDesc->uLength = uLength; //The card pads short frames.
	pDesc->uStatus = 0;
	pDesc->uCommand = TX_CMD_EOP | TX_CMD_FCS | TX_CMD_RS;
	gTxNext = (gTxNext + 1) % TX_COUNT;
	WriteReg(REG_TDT, gTxNext);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint E1000Receive(byte *pOut, uint uQueue)
{
	while(true)
	{
		E1000RX *pDesc = &gRx[gRxNext];
		if(!(pDesc->uStatus & DESC_DONE))
		{
			return 0;
		}

		const uint uLength = pDesc->uLength;
		const bool bGood = (pDesc->uStatus & 0x02) && !pDesc->uErrors && uLength >= 14 && uLength <= ETH_MAX_FRAME; //End of packet.
		if(bGood)
		{
			memcpy(pOut, gRxBuffers + gRxNext * BUFFER_SIZE, uLength);
		}

		pDesc->uStatus = 0;
		WriteReg(REG_RDT, gRxNext); //Give it back: the tail is the last descriptor that the card may fill.
		gRxNext = (gRxNext + 1) % RX_COUNT;
		if(bGood)
		{
			return uLength;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void E1000Acknowledge(void)
{
	(void)ReadReg(REG_ICR); //Reading clears it.
}

static void E1000EnableInterrupts(uint uQueue)
{
	WriteReg(REG_IMS, 0x80 | 0x40 | 0x10); //A frame arrived, the ring overflowed, the ring is almost full.
}

static void E1000DisableInterrupts(uint uQueue)
{
	WriteReg(REG_IMC, 0xFFFFFFFFu);
	(void)ReadReg(REG_STATUS); //The card has to let go of its line before the handler ends.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool StartDriver(DRIVERSTART *pStart)
{
	NETDEVICE *pDevice = pStart->pNetwork;
	const PCIDEVICE *pPci = pStart->pPci;
	const uintptr_t uAddress = PCI::MemoryBase(pPci);
	for(const ushort *pPage = gPages; *pPage != 0xFFFF; pPage++)
	{
		if(!uAddress || !Paging_MapRegisters(uAddress + *pPage))
		{
			return false;
		}
	}
	gRegisters = (volatile byte *)RegistersToPointer(uAddress);
	PCI::Enable(pPci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);

	WriteReg(REG_IMC, 0xFFFFFFFFu);
	WriteReg(REG_CTRL, ReadReg(REG_CTRL) | CTRL_RESET);
	Sleep(20); //A real 82541 needs this long to read its EEPROM.
	WriteReg(REG_IMC, 0xFFFFFFFFu);	//No interrupts until EnableInterrupts().
	WriteReg(REG_CTRL, (ReadReg(REG_CTRL) | CTRL_SLU | CTRL_ASDE) & ~CTRL_RESET);

	//The card loads its address from the EEPROM into the first receive address. Read the EEPROM if it did not.
	const uint uLow = ReadReg(REG_RAL);
	const uint uHigh = ReadReg(REG_RAH);
	if(uLow || (uHigh & 0xFFFF))
	{
		for(uint uByte = 0; uByte < 4; uByte++)
		{
			pDevice->uMac[uByte] = (uLow >> (uByte * 8)) & 0xFF;
		}
		pDevice->uMac[4] = uHigh & 0xFF;
		pDevice->uMac[5] = (uHigh >> 8) & 0xFF;
	}
	else{
		const bool b82541 = (pPci->uDeviceId == 0x1019 || pPci->uDeviceId == 0x1076 || pPci->uDeviceId == 0x107C);
		for(uint uWord = 0; uWord < 3; uWord++)
		{
			const ushort uValue = ReadEeprom(uWord, b82541);
			pDevice->uMac[uWord * 2] = uValue & 0xFF;
			pDevice->uMac[uWord * 2 + 1] = uValue >> 8;
		}
	}
	const byte *pMac = pDevice->uMac;
	WriteReg(REG_RAL, pMac[0] | ((uint)pMac[1] << 8) | ((uint)pMac[2] << 16) | ((uint)pMac[3] << 24));
	WriteReg(REG_RAH, pMac[4] | ((uint)pMac[5] << 8) | RAH_VALID);
	for(uint uEntry = 0; uEntry < 128; uEntry++)
	{
		WriteReg(REG_MTA + uEntry * 4, 0);
	}

	gRx = (E1000RX *)calloc(RX_COUNT, sizeof(E1000RX));
	gTx = (E1000TX *)calloc(TX_COUNT, sizeof(E1000TX));
	gRxBuffers = (byte *)malloc(RX_COUNT * BUFFER_SIZE);
	gTxBuffers = (byte *)malloc(TX_COUNT * BUFFER_SIZE);
	if(!gRx || !gTx || !gRxBuffers || !gTxBuffers || (DeviceAddress(gRx) & 15) || (DeviceAddress(gTx) & 15))
	{
		return false;
	}
	for(uint uDesc = 0; uDesc < RX_COUNT; uDesc++)
	{
		gRx[uDesc].uAddressLow = DeviceAddress(gRxBuffers + uDesc * BUFFER_SIZE);
	}
	for(uint uDesc = 0; uDesc < TX_COUNT; uDesc++)
	{
		gTx[uDesc].uAddressLow = DeviceAddress(gTxBuffers + uDesc * BUFFER_SIZE);
	}
	gRxNext = 0;
	gTxNext = 0;

	WriteReg(REG_RDBAL, DeviceAddress(gRx));
	WriteReg(REG_RDBAH, 0);
	WriteReg(REG_RDLEN, RX_COUNT * sizeof(E1000RX));
	WriteReg(REG_RDH, 0);
	WriteReg(REG_RDT, RX_COUNT - 1);
	WriteReg(REG_RCTL, RCTL_ENABLE | RCTL_BROADCAST | RCTL_STRIP_CRC);

	WriteReg(REG_TDBAL, DeviceAddress(gTx));
	WriteReg(REG_TDBAH, 0);
	WriteReg(REG_TDLEN, TX_COUNT * sizeof(E1000TX));
	WriteReg(REG_TDH, 0);
	WriteReg(REG_TDT, 0);
	WriteReg(REG_TCTL, TCTL_ENABLE | TCTL_PAD | (0x0F << 4) | (0x40 << 12));
	WriteReg(REG_TIPG, 0x0060200A);

	pDevice->sName = "Intel PRO/1000 (e1000)";
	pDevice->uIrq = PCI::Irq(pPci);
	pDevice->EnableInterrupts = E1000EnableInterrupts;
	pDevice->DisableInterrupts = E1000DisableInterrupts;
	pDevice->Acknowledge = E1000Acknowledge;
	pDevice->Send = E1000Send;
	pDevice->Receive = E1000Receive;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
