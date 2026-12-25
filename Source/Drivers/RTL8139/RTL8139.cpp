////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RTL8139_CPP_
#define _RTL8139_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Realtek 8139, a common 100 Mbit/s card that QEMU also emulates.

    Received frames go into one ring buffer in memory, each with a header of status and length. Frames are sent from four
        buffers in turn.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Realtek 8139", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_PCI, { 0x10EC, 0x8139 } }
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RTL_IDR(n)		(gBase + 0x00 + (n))
#define RTL_TSD(n)		(gBase + 0x10 + (n) * 4)	//Transmit status.
#define RTL_TSAD(n)		(gBase + 0x20 + (n) * 4)	//Transmit address.
#define RTL_RBSTART		(gBase + 0x30)
#define RTL_CR			(gBase + 0x37)
#define RTL_CAPR		(gBase + 0x38)				//Where the driver has read up to, minus 16.
#define RTL_IMR			(gBase + 0x3C)
#define RTL_ISR			(gBase + 0x3E)
#define RTL_TCR			(gBase + 0x40)
#define RTL_RCR			(gBase + 0x44)
#define RTL_CONFIG1		(gBase + 0x52)

#define CR_BUFFER_EMPTY	0x01
#define CR_TX_ENABLE	0x04
#define CR_RX_ENABLE	0x08
#define CR_RESET		0x10
#define TSD_OWN			0x2000u					//Set when the card has copied the frame.
#define TSD_THRESHOLD	(8u << 16)				//Sending starts with 256 bytes in the card. With 0 it is 8, and a slow bus does not keep up.

#define RCR_SETTINGS	(0x0A | 0x80 | (7 << 8))	//Our address and broadcasts, no wrapping, unlimited DMA bursts.
#define RX_WRITING		0xFFF0					//The length while the card still writes the frame.

#define RX_SIZE			8192						//The ring, and 16 + 1536 more because frames do not wrap.
#define TX_BUFFERS		4
#define TX_SIZE			1536

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint gBase;
static byte *gRxBuffer;
static byte *gTxBuffers;
static uint gRxOffset;
static uint gTxNext;
static bool gTxUsed[TX_BUFFERS];


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool RTL8139Send(const byte *pFrame, uint uLength, uint uQueue)
{
	if(uLength > ETH_MAX_FRAME)
	{
		return false;
	}
	for(uint uTry = 0; gTxUsed[gTxNext] && !(inportl(RTL_TSD(gTxNext)) & TSD_OWN); uTry++)
	{
		if(uTry > 200000)
		{
			return false;
		}
	}

	byte *pBuffer = gTxBuffers + gTxNext * TX_SIZE;
	memcpy(pBuffer, pFrame, uLength);
	if(uLength < ETH_MIN_FRAME)
	{
		memset(pBuffer + uLength, 0, ETH_MIN_FRAME - uLength);
		uLength = ETH_MIN_FRAME;
	}
	outportl(RTL_TSAD(gTxNext), DeviceAddress(pBuffer));
	outportl(RTL_TSD(gTxNext), TSD_THRESHOLD | uLength); //Clearing the OWN bit starts sending.
	gTxUsed[gTxNext] = true;
	gTxNext = (gTxNext + 1) % TX_BUFFERS;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Starts receiving again with an empty ring. After a damaged header nobody knows where the next frame is.
static void RestartReceiver(void)
{
	outportb(RTL_CR, CR_TX_ENABLE);
	outportb(RTL_CR, CR_RX_ENABLE | CR_TX_ENABLE);
	outportl(RTL_RCR, RCR_SETTINGS);
	gRxOffset = 0;
	outportw(RTL_CAPR, (ushort)(0 - 16));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint RTL8139Receive(byte *pOut, uint uQueue)
{
	if(!(inportb(RTL_CR) & CR_BUFFER_EMPTY))
	{
		const byte *pHeader = gRxBuffer + gRxOffset;
		const uint uStatus = pHeader[0] | ((uint)pHeader[1] << 8);
		const uint uLength = pHeader[2] | ((uint)pHeader[3] << 8); //With the CRC.

		if(uLength == RX_WRITING)
		{
			return 0;
		}
		if(!(uStatus & 0x01) || uLength < 4 + 14 || uLength > ETH_MAX_FRAME + 4)
		{
			Serial->Log("Network: a damaged frame (status %x, length %u), receiving starts again.", uStatus, uLength);
			RestartReceiver();
			return 0;
		}
		memcpy(pOut, pHeader + 4, uLength - 4);

		gRxOffset = (gRxOffset + uLength + 4 + 3) & ~3u;
		gRxOffset %= RX_SIZE;
		outportw(RTL_CAPR, (ushort)(gRxOffset - 16));
		return uLength - 4;
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void RTL8139Acknowledge(void)
{
	outportw(RTL_ISR, inportw(RTL_ISR)); //The bits are cleared by writing 1.
}

static void RTL8139EnableInterrupts(uint uQueue)
{
	outportw(RTL_IMR, 0x0053); //Received, receive error, buffer overflow, FIFO overflow.
}

static void RTL8139DisableInterrupts(uint uQueue)
{
	outportw(RTL_IMR, 0);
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

	outportb(RTL_CONFIG1, 0);	//Power on.
	outportb(RTL_CR, CR_RESET);
	for(uint uTry = 0; (inportb(RTL_CR) & CR_RESET) && uTry < 100000; uTry++);

	for(uint uByte = 0; uByte < 6; uByte++)
	{
		pDevice->uMac[uByte] = inportb(RTL_IDR(uByte));
	}

	gRxBuffer = (byte *)calloc(RX_SIZE + 16 + 1536, 1);
	gTxBuffers = (byte *)malloc(TX_BUFFERS * TX_SIZE);
	if(!gRxBuffer || !gTxBuffers)
	{
		return false;
	}
	gRxOffset = 0;
	gTxNext = 0;
	memset(gTxUsed, 0, sizeof(gTxUsed));

	outportl(RTL_RBSTART, DeviceAddress(gRxBuffer));
	outportw(RTL_IMR, 0);		//No interrupts until EnableInterrupts().
	outportw(RTL_ISR, 0xFFFF);
	outportb(RTL_CR, CR_RX_ENABLE | CR_TX_ENABLE);
	outportl(RTL_RCR, RCR_SETTINGS);
	outportl(RTL_TCR, 6 << 8);	//DMA bursts of 1024 bytes.
	outportw(RTL_CAPR, (ushort)(0 - 16));

	pDevice->sName = "Realtek 8139";
	pDevice->uIOBase = gBase;
	pDevice->uIrq = PCI::Irq(pPci);
	pDevice->EnableInterrupts = RTL8139EnableInterrupts;
	pDevice->DisableInterrupts = RTL8139DisableInterrupts;
	pDevice->Acknowledge = RTL8139Acknowledge;
	pDevice->Send = RTL8139Send;
	pDevice->Receive = RTL8139Receive;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
