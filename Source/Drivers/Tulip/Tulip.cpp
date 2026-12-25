////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TULIP_CPP_
#define _TULIP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The DEC 21140 "Tulip" and compatible cards. Hyper-V emulates it as the Legacy Network Adapter, in generation 1
        machines.

    The card reads and writes rings of descriptors in memory by itself (bus mastering). Its registers (CSR0 to CSR15) are
        I/O ports 8 bytes apart. The MAC address is in a serial EEPROM (the SROM), read bit by bit through CSR9. The card
        only receives frames for the addresses in a "setup frame", which is sent like a normal frame.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "DEC 21140 and 21143 (Tulip), Hyper-V legacy", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_PCI, { 0x1011, 0x0009 } },	//21140, also the legacy card of Hyper-V.
	{ DRIVERBUS_PCI, { 0x1011, 0x0019 } },	//21142 and 21143.
	{ DRIVERBUS_PCI, { 0x1011, 0x0014 } }	//21041.
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CSR(n)				(gBase + (n) * 8)

#define CSR0_RESET			0x00000001u
#define CSR0_BURST_8		0x00000800u	//Bus transfers of 8 longwords.
#define CSR5_RX_STOPPED		0x00000100u
#define CSR7_RX				0x00000040u	//Interrupt for a received frame.
#define CSR7_RX_UNAVAILABLE	0x00000080u	//And when the ring is full.
#define CSR7_ABNORMAL		0x00008000u
#define CSR7_NORMAL			0x00010000u
#define CSR6_START_RX		0x00000002u
#define CSR6_START_TX		0x00002000u
#define CSR6_FULL_DUPLEX	0x00000200u
#define CSR6_PORT_MII		0x00040000u	//100 Mbit/s, which is all the emulated card supports.
#define CSR6_STORE_FORWARD	0x00200000u	//Starts sending only when the whole frame is in the card.

#define DESC_OWN			0x80000000u	//The card owns the descriptor.
#define RDES0_ERROR			0x00008000u
#define RDES0_FIRST			0x00000200u
#define RDES0_LAST			0x00000100u
#define RDES1_END_OF_RING	0x02000000u
#define TDES1_END_OF_RING	0x02000000u
#define TDES1_SETUP			0x08000000u
#define TDES1_FIRST			0x20000000u
#define TDES1_LAST			0x40000000u

#define RX_COUNT			256		//A frame that finds the ring full is lost. With 16, whole connections never got through under load.
#define TX_COUNT			8
#define BUFFER_SIZE			1536
#define SETUP_FRAME_SIZE	192

//The serial EEPROM, through CSR9.
#define SROM_SELECT			0x4800u	//Serial ROM, read.
#define SROM_CS				0x0001u
#define SROM_CLOCK			0x0002u
#define SROM_DATA_IN		0x0004u	//To the ROM.
#define SROM_DATA_OUT		0x0008u	//From the ROM.

typedef struct _tag_Tulip_Descriptor {
	volatile uint uStatus;
	volatile uint uControl;
	volatile uint uBuffer1;
	volatile uint uBuffer2;
} TULIPDESC;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint gBase;
static TULIPDESC *gRx;
static TULIPDESC *gTx;
static byte *gRxBuffers;
static byte *gTxBuffers;
static uint gRxNext;
static uint gTxNext;


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SromDelay(void)
{
	for(int iRead = 0; iRead < 4; iRead++)
	{
		(void)inportl(CSR(9)); //About a microsecond each.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reads one 16-bit word of the SROM: a read command and the address go in bit by bit, then the data comes out.
static ushort ReadSrom(uint uAddress, uint uAddressBits)
{
	const uint uCommand = (6 << uAddressBits) | uAddress; //Start bit, read (10) and the address.
	outportl(CSR(9), SROM_SELECT);
	outportl(CSR(9), SROM_SELECT | SROM_CS);
	SromDelay();

	for(int iBit = 2 + uAddressBits; iBit >= 0; iBit--)
	{
		const uint uData = (uCommand & (1u << iBit)) ? SROM_DATA_IN : 0;
		outportl(CSR(9), SROM_SELECT | SROM_CS | uData);
		SromDelay();
		outportl(CSR(9), SROM_SELECT | SROM_CS | uData | SROM_CLOCK);
		SromDelay();
	}
	outportl(CSR(9), SROM_SELECT | SROM_CS);

	uint uValue = 0;
	for(int iBit = 0; iBit < 16; iBit++)
	{
		outportl(CSR(9), SROM_SELECT | SROM_CS | SROM_CLOCK);
		SromDelay();
		uValue = (uValue << 1) | ((inportl(CSR(9)) & SROM_DATA_OUT) ? 1 : 0);
		outportl(CSR(9), SROM_SELECT | SROM_CS);
		SromDelay();
	}
	outportl(CSR(9), SROM_SELECT);
	return uValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsValidMac(const byte *pMac)
{
	const bool bZero = !(pMac[0] | pMac[1] | pMac[2] | pMac[3] | pMac[4] | pMac[5]);
	return !bZero && !(pMac[0] & 1); //Not empty, and not a group address (which also rejects FF:FF:...).
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The address is at byte 20 in the standard SROM format, and at byte 0 in some older cards.
static bool ReadMac(byte *pMac)
{
	static const uint uAddressBits[] = { 6, 8 };
	static const uint uOffsets[] = { 10, 0 }; //In words.

	for(uint uBits = 0; uBits < 2; uBits++)
	{
		for(uint uOffset = 0; uOffset < 2; uOffset++)
		{
			for(uint uWord = 0; uWord < 3; uWord++)
			{
				const ushort uValue = ReadSrom(uOffsets[uOffset] + uWord, uAddressBits[uBits]);
				pMac[uWord * 2] = uValue & 0xFF;
				pMac[uWord * 2 + 1] = uValue >> 8;
			}
			if(IsValidMac(pMac))
			{
				return true;
			}
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Counts port reads of about a microsecond, because this can run in the timer interrupt, where the ticks stand still.
static bool WaitForTx(TULIPDESC *pDesc)
{
	for(uint uTry = 0; uTry < 200000; uTry++)
	{
		if(!(pDesc->uStatus & DESC_OWN))
		{
			return true;
		}
		(void)inportl(CSR(5));
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool TulipSend(const byte *pFrame, uint uLength, uint uQueue)
{
	TULIPDESC *pDesc = &gTx[gTxNext];
	if(uLength > ETH_MAX_FRAME || !WaitForTx(pDesc))
	{
		return false;
	}

	byte *pBuffer = gTxBuffers + gTxNext * BUFFER_SIZE;
	memcpy(pBuffer, pFrame, uLength);
	if(uLength < ETH_MIN_FRAME)
	{
		memset(pBuffer + uLength, 0, ETH_MIN_FRAME - uLength);
		uLength = ETH_MIN_FRAME;
	}

	pDesc->uControl = TDES1_FIRST | TDES1_LAST | uLength | ((gTxNext == TX_COUNT - 1) ? TDES1_END_OF_RING : 0);
	pDesc->uStatus = DESC_OWN;
	outportl(CSR(1), 1); //Transmit poll demand: look at the ring now.
	gTxNext = (gTxNext + 1) % TX_COUNT;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint TulipReceive(byte *pOut, uint uQueue)
{
	while(true)
	{
		TULIPDESC *pDesc = &gRx[gRxNext];
		const uint uStatus = pDesc->uStatus;
		if(uStatus & DESC_OWN)
		{
			return 0;
		}

		uint uLength = (uStatus >> 16) & 0x3FFF;
		const bool bGood = !(uStatus & RDES0_ERROR) && (uStatus & RDES0_FIRST) && (uStatus & RDES0_LAST)
			&& uLength >= 4 + 14 && uLength - 4 <= ETH_MAX_FRAME;
		if(bGood)
		{
			uLength -= 4; //The CRC.
			memcpy(pOut, gRxBuffers + gRxNext * BUFFER_SIZE, uLength);
		}

		//Give it back to the card.
		pDesc->uStatus = DESC_OWN;
		gRxNext = (gRxNext + 1) % RX_COUNT;
		if(inportl(CSR(5)) & CSR5_RX_STOPPED)
		{
			outportl(CSR(5), CSR5_RX_STOPPED);
		}
		outportl(CSR(2), 1); //Receive poll demand, in case it ran out of descriptors.

		if(bGood)
		{
			return uLength;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The perfect filter: 16 addresses of 3 words each, every word in the low half of a longword. Ours and broadcast.
static bool SendSetupFrame(const byte *pMac)
{
	TULIPDESC *pDesc = &gTx[gTxNext];
	uint *pSetup = (uint *)(gTxBuffers + gTxNext * BUFFER_SIZE);
	for(uint uEntry = 0; uEntry < 16; uEntry++)
	{
		for(uint uWord = 0; uWord < 3; uWord++)
		{
			pSetup[uEntry * 3 + uWord] = (uEntry == 1) ? 0xFFFF : (pMac[uWord * 2] | ((uint)pMac[uWord * 2 + 1] << 8));
		}
	}

	pDesc->uControl = TDES1_SETUP | SETUP_FRAME_SIZE | ((gTxNext == TX_COUNT - 1) ? TDES1_END_OF_RING : 0);
	pDesc->uStatus = DESC_OWN;
	outportl(CSR(1), 1);
	gTxNext = (gTxNext + 1) % TX_COUNT;
	return WaitForTx(pDesc);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TulipAcknowledge(void)
{
	outportl(CSR(5), inportl(CSR(5)) & 0x0001FFFFu); //The status bits are cleared by writing 1.
}

static void TulipEnableInterrupts(uint uQueue)
{
	outportl(CSR(7), CSR7_NORMAL | CSR7_ABNORMAL | CSR7_RX_UNAVAILABLE | CSR7_RX);
}

static void TulipDisableInterrupts(uint uQueue)
{
	outportl(CSR(7), 0);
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
	PCI::Enable(pPci, PCI_COMMAND_IO | PCI_COMMAND_BUSMASTER);

	outportl(CSR(0), CSR0_RESET);
	Sleep(10);
	outportl(CSR(0), CSR0_BURST_8);
	Sleep(1);
	outportl(CSR(7), 0);			//No interrupts until EnableInterrupts().
	outportl(CSR(5), 0xFFFFFFFFu);	//Clear all status bits.

	if(!ReadMac(pDevice->uMac))
	{
		Serial->Log("Tulip: the SROM has no valid MAC address.");
		return false;
	}

	gRx = (TULIPDESC *)calloc(RX_COUNT, sizeof(TULIPDESC));
	gTx = (TULIPDESC *)calloc(TX_COUNT, sizeof(TULIPDESC));
	gRxBuffers = (byte *)malloc(RX_COUNT * BUFFER_SIZE);
	gTxBuffers = (byte *)malloc(TX_COUNT * BUFFER_SIZE);
	if(!gRx || !gTx || !gRxBuffers || !gTxBuffers)
	{
		return false;
	}

	//Physical memory is mapped at its own address in the kernel, so pointers are what the card needs.
	for(uint uDesc = 0; uDesc < RX_COUNT; uDesc++)
	{
		gRx[uDesc].uBuffer1 = DeviceAddress(gRxBuffers + uDesc * BUFFER_SIZE);
		gRx[uDesc].uControl = BUFFER_SIZE | ((uDesc == RX_COUNT - 1) ? RDES1_END_OF_RING : 0);
		gRx[uDesc].uStatus = DESC_OWN;
	}
	for(uint uDesc = 0; uDesc < TX_COUNT; uDesc++)
	{
		gTx[uDesc].uBuffer1 = DeviceAddress(gTxBuffers + uDesc * BUFFER_SIZE);
		gTx[uDesc].uControl = (uDesc == TX_COUNT - 1) ? TDES1_END_OF_RING : 0;
	}
	gRxNext = 0;
	gTxNext = 0;

	outportl(CSR(3), DeviceAddress(gRx));
	outportl(CSR(4), DeviceAddress(gTx));
	outportl(CSR(6), CSR6_STORE_FORWARD | CSR6_PORT_MII | CSR6_FULL_DUPLEX | CSR6_START_TX);
	if(!SendSetupFrame(pDevice->uMac))
	{
		Serial->Log("Tulip: the card did not take the setup frame.");
		return false;
	}
	outportl(CSR(6), CSR6_STORE_FORWARD | CSR6_PORT_MII | CSR6_FULL_DUPLEX | CSR6_START_TX | CSR6_START_RX);

	pDevice->sName = "DEC 21140 (Tulip)";
	pDevice->uIOBase = gBase;
	pDevice->uIrq = PCI::Irq(pPci);
	pDevice->EnableInterrupts = TulipEnableInterrupts;
	pDevice->DisableInterrupts = TulipDisableInterrupts;
	pDevice->Acknowledge = TulipAcknowledge;
	pDevice->Send = TulipSend;
	pDevice->Receive = TulipReceive;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
