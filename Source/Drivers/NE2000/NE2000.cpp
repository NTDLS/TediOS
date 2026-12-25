////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NE2000_CPP_
#define _NE2000_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    NE2000 and compatible cards, with the DP8390 chip: the ISA cards at one of the usual I/O ports, and the PCI versions
        like the Realtek 8029.

    The card has 16 KB of its own memory, at 0x4000 to 0x8000 in pages of 256 bytes. The first pages hold a frame to send,
        the others are a ring of received frames. All data goes through the data port ("remote DMA"), 16 bits at a time.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "NE2000", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_PCI, { 0x10EC, 0x8029 } },	//Realtek.
	{ DRIVERBUS_PCI, { 0x1050, 0x5A5A } },	//Winbond.
	{ DRIVERBUS_ISA }
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Page 0 registers.
#define NE_CR			(gBase + 0x00)	//Command.
#define NE_PSTART		(gBase + 0x01)
#define NE_PSTOP		(gBase + 0x02)
#define NE_BNRY			(gBase + 0x03)	//Boundary: the last page that was read.
#define NE_TPSR			(gBase + 0x04)
#define NE_TBCR0		(gBase + 0x05)
#define NE_TBCR1		(gBase + 0x06)
#define NE_ISR			(gBase + 0x07)
#define NE_RSAR0		(gBase + 0x08)
#define NE_RSAR1		(gBase + 0x09)
#define NE_RBCR0		(gBase + 0x0A)
#define NE_RBCR1		(gBase + 0x0B)
#define NE_RCR			(gBase + 0x0C)
#define NE_TCR			(gBase + 0x0D)
#define NE_DCR			(gBase + 0x0E)
#define NE_IMR			(gBase + 0x0F)
//Page 1 registers.
#define NE_PAR(n)		(gBase + 0x01 + (n))
#define NE_CURR			(gBase + 0x07)	//The page where the next frame will be received.
#define NE_MAR(n)		(gBase + 0x08 + (n))

#define NE_DATA			(gBase + 0x10)
#define NE_RESET		(gBase + 0x1F)

#define CR_STOP			0x01
#define CR_START		0x02
#define CR_TRANSMIT		0x04
#define CR_DMA_READ		0x08
#define CR_DMA_WRITE	0x10
#define CR_DMA_ABORT	0x20
#define CR_PAGE1		0x40

#define ISR_RX			0x01
#define ISR_RX_ERROR	0x04
#define ISR_TX			0x02
#define ISR_TX_ERROR	0x08
#define ISR_OVERWRITE	0x10
#define ISR_DMA_DONE	0x40
#define ISR_RESET		0x80

#define TX_PAGE			0x40	//6 pages, for one full frame.
#define RX_FIRST		0x46
#define RX_STOP			0x80

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint gBase;
static byte gNextPage;
static bool gSending;
static byte gMac[6];
static byte gImr;					//The interrupts that EnableInterrupts() turned on, StartCard() keeps them.

static const ushort gIsaPorts[] = { 0x300, 0x280, 0x320, 0x340, 0x360, 0x240, 0 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool WaitForIsr(byte uBits)
{
	for(uint uTry = 0; uTry < 100000; uTry++)
	{
		if(inportb(NE_ISR) & uBits)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reads from the memory of the card. uBytes is rounded up to an even number, so pOut must have room for that.
static void RemoteRead(uint uAddress, void *pOut, uint uBytes)
{
	uBytes = (uBytes + 1) & ~1u;
	outportb(NE_CR, CR_START | CR_DMA_ABORT);
	outportb(NE_ISR, ISR_DMA_DONE);
	outportb(NE_RBCR0, uBytes & 0xFF);
	outportb(NE_RBCR1, uBytes >> 8);
	outportb(NE_RSAR0, uAddress & 0xFF);
	outportb(NE_RSAR1, uAddress >> 8);
	outportb(NE_CR, CR_START | CR_DMA_READ);
	inportsw(NE_DATA, pOut, uBytes / 2);
	WaitForIsr(ISR_DMA_DONE);
	outportb(NE_ISR, ISR_DMA_DONE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void RemoteWrite(uint uAddress, const void *pIn, uint uBytes)
{
	uBytes = (uBytes + 1) & ~1u;
	outportb(NE_CR, CR_START | CR_DMA_ABORT);
	outportb(NE_ISR, ISR_DMA_DONE);
	outportb(NE_RBCR0, uBytes & 0xFF);
	outportb(NE_RBCR1, uBytes >> 8);
	outportb(NE_RSAR0, uAddress & 0xFF);
	outportb(NE_RSAR1, uAddress >> 8);
	outportb(NE_CR, CR_START | CR_DMA_WRITE);
	outportsw(NE_DATA, pIn, uBytes / 2);
	WaitForIsr(ISR_DMA_DONE);
	outportb(NE_ISR, ISR_DMA_DONE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Stops the card and sets up its memory and address. Also used to recover when the receive ring overflowed.
static void StartCard(void)
{
	outportb(NE_CR, CR_STOP | CR_DMA_ABORT);
	outportb(NE_DCR, 0x49);			//16-bit transfers, normal mode, FIFO threshold of 8 bytes.
	outportb(NE_RBCR0, 0);
	outportb(NE_RBCR1, 0);
	outportb(NE_RCR, 0x20);			//Monitor mode while setting up.
	outportb(NE_TCR, 0x02);			//Internal loopback while setting up.
	outportb(NE_TPSR, TX_PAGE);
	outportb(NE_PSTART, RX_FIRST);
	outportb(NE_PSTOP, RX_STOP);
	outportb(NE_BNRY, RX_FIRST);
	outportb(NE_ISR, 0xFF);
	outportb(NE_IMR, gImr);

	outportb(NE_CR, CR_PAGE1 | CR_STOP | CR_DMA_ABORT);
	for(uint uByte = 0; uByte < 6; uByte++)
	{
		outportb(NE_PAR(uByte), gMac[uByte]);
	}
	for(uint uByte = 0; uByte < 8; uByte++)
	{
		outportb(NE_MAR(uByte), 0);
	}
	gNextPage = RX_FIRST + 1;
	outportb(NE_CURR, gNextPage);

	outportb(NE_CR, CR_START | CR_DMA_ABORT);
	outportb(NE_TCR, 0x00);			//Normal sending.
	outportb(NE_RCR, 0x04);			//Our address and broadcasts.
	gSending = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool NE2000Send(const byte *pFrame, uint uLength, uint uQueue)
{
	if(uLength > ETH_MAX_FRAME)
	{
		return false;
	}

	//One frame at a time: wait for the previous one.
	if(gSending)
	{
		WaitForIsr(ISR_TX | ISR_TX_ERROR);
		outportb(NE_ISR, ISR_TX | ISR_TX_ERROR);
	}

	static byte uPadded[ETH_MAX_FRAME + 1];
	if(uLength < ETH_MIN_FRAME)
	{
		memcpy(uPadded, pFrame, uLength);
		memset(uPadded + uLength, 0, ETH_MIN_FRAME - uLength);
		pFrame = uPadded;
		uLength = ETH_MIN_FRAME;
	}
	else if(uLength & 1)
	{
		memcpy(uPadded, pFrame, uLength); //The last word reads one byte past the frame.
		uPadded[uLength] = 0;
		pFrame = uPadded;
	}

	RemoteWrite(TX_PAGE << 8, pFrame, uLength);
	outportb(NE_TPSR, TX_PAGE);
	outportb(NE_TBCR0, uLength & 0xFF);
	outportb(NE_TBCR1, uLength >> 8);
	outportb(NE_CR, CR_START | CR_TRANSMIT | CR_DMA_ABORT);
	gSending = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint NE2000Receive(byte *pOut, uint uQueue)
{
	while(true)
	{
		if(inportb(NE_ISR) & ISR_OVERWRITE)
		{
			Serial->Log("NE2000: the receive ring overflowed, frames were lost.");
			StartCard();
			return 0;
		}

		outportb(NE_CR, CR_PAGE1 | CR_START | CR_DMA_ABORT);
		const byte uCurrent = inportb(NE_CURR);
		outportb(NE_CR, CR_START | CR_DMA_ABORT);
		if(uCurrent == gNextPage)
		{
			return 0;
		}

		//Each frame starts with a header: status, next page and length (with the CRC).
		byte uHeader[4];
		RemoteRead(gNextPage << 8, uHeader, 4);
		const uint uLength = (uHeader[2] | ((uint)uHeader[3] << 8)) - 4;
		const byte uNext = uHeader[1];
		const bool bGood = (uHeader[0] & 0x01) && uLength >= 14 && uLength <= ETH_MAX_FRAME
			&& uNext >= RX_FIRST && uNext < RX_STOP;

		if(!bGood)
		{
			//The ring can not be trusted anymore.
			Serial->Log("NE2000: a bad frame header, the card is started again.");
			StartCard();
			return 0;
		}

		//The frame can wrap around the end of the ring.
		const uint uStart = (gNextPage << 8) + 4;
		const uint uToEnd = (RX_STOP << 8) - uStart;
		static byte uBuffer[ETH_MAX_FRAME + 1];
		if(uLength <= uToEnd)
		{
			RemoteRead(uStart, uBuffer, uLength);
		}
		else{
			RemoteRead(uStart, uBuffer, uToEnd);
			RemoteRead(RX_FIRST << 8, uBuffer + uToEnd, uLength - uToEnd);
		}
		memcpy(pOut, uBuffer, uLength);

		gNextPage = uNext;
		outportb(NE_BNRY, (uNext == RX_FIRST) ? RX_STOP - 1 : uNext - 1);
		outportb(NE_ISR, ISR_RX);
		return uLength;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static void NE2000Acknowledge(void)
{
	outportb(NE_ISR, ISR_RX | ISR_RX_ERROR); //Receive() handles an overflow itself.
}

static void NE2000EnableInterrupts(uint uQueue)
{
	gImr = ISR_RX | ISR_RX_ERROR | ISR_OVERWRITE;
	outportb(NE_IMR, gImr);
}
//There is no function that turns them off: this register is another one while the driver reads from the second page of registers, and the handler can
//	run on another CPU just then.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Which interrupt does an ISA card use? It is set with jumpers or a setup application, so the card is asked to interrupt
        while the lines are masked, and the interrupt controller displays which line it came on. Lines that a driver already
        uses are not tried. The masked request is delivered later, when the line is unmasked, which does no harm.

    The card raises its line while a bit is set in both ISR and IMR. A read from its memory sets "remote DMA done" in ISR
        first, then IMR lets it through, and the line must stay up while the controller is read: the controller forgets
        a request whose line went down again.
*/
static byte FindIsaIrq(void)
{
	ushort uCandidates = (1 << 3) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10) | (1 << 11) | (1 << 15);
	for(uint uIrq = 0; uIrq < 16; uIrq++)
	{
		if(IRQ_InUse(uIrq))
		{
			uCandidates &= ~(1 << uIrq);
		}
	}

	const uint uFlags = Irq_Save();
	const byte uMaster = inportb(0x21);
	const byte uSlave = inportb(0xA1);
	outportb(0x21, uMaster | (uCandidates & 0xFF));
	outportb(0xA1, uSlave | (uCandidates >> 8));

	outportb(NE_IMR, 0);
	outportb(NE_CR, CR_START | CR_DMA_ABORT);
	outportb(NE_ISR, 0xFF);
	outportb(NE_RBCR0, 4);
	outportb(NE_RBCR1, 0);
	outportb(NE_RSAR0, 0);
	outportb(NE_RSAR1, 0);
	outportb(NE_CR, CR_START | CR_DMA_READ);
	ushort uDummy[2];
	inportsw(NE_DATA, uDummy, 2);
	WaitForIsr(ISR_DMA_DONE);

	const ushort uBefore = IRQ_Pending();
	outportb(NE_IMR, ISR_DMA_DONE); //Now the line goes up.
	Delay(1);
	const ushort uAfter = IRQ_Pending();
	outportb(NE_IMR, 0);
	outportb(NE_ISR, 0xFF);

	outportb(0x21, uMaster);
	outportb(0xA1, uSlave);
	Irq_Restore(uFlags);

	const ushort uNew = uAfter & ~uBefore & uCandidates;
	for(uint uIrq = 0; uIrq < 16; uIrq++)
	{
		if(uNew == (1 << uIrq))
		{
			return (byte)uIrq;
		}
	}
	Serial->Log("NE2000: could not find the interrupt of the ISA card (lines 0x%x).", uNew);
	return NO_IRQ;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Is there an NE2000 at the port? It must reset, and its address PROM must end with the "WW" signature of the NE2000.
static bool Detect(uint uBase)
{
	gBase = uBase;
	const byte uReset = inportb(NE_RESET);
	outportb(NE_RESET, uReset);
	if(!WaitForIsr(ISR_RESET))
	{
		return false;
	}
	outportb(NE_ISR, 0xFF);

	outportb(NE_CR, CR_STOP | CR_DMA_ABORT);
	outportb(NE_DCR, 0x49);
	outportb(NE_RBCR0, 0);
	outportb(NE_RBCR1, 0);
	outportb(NE_IMR, 0);
	outportb(NE_RCR, 0x20);
	outportb(NE_TCR, 0x02);

	//In 16-bit mode, each byte of the PROM is in the low half of a word.
	ushort uProm[16];
	RemoteRead(0, uProm, sizeof(uProm));
	if((uProm[14] & 0xFF) != 0x57 || (uProm[15] & 0xFF) != 0x57)
	{
		return false;
	}
	for(uint uByte = 0; uByte < 6; uByte++)
	{
		gMac[uByte] = uProm[uByte] & 0xFF;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool StartDriver(DRIVERSTART *pStart)
{
	NETDEVICE *pDevice = pStart->pNetwork;
	const PCIDEVICE *pPci = pStart->pPci;
	bool bFound = false;
	gImr = 0;
	if(pPci)
	{
		PCI::Enable(pPci, PCI_COMMAND_IO);
		bFound = PCI::IOBase(pPci) && Detect(PCI::IOBase(pPci));
		pDevice->sName = "NE2000 (PCI)";
	}

	//An ISA card that does not answer leaves the port at 0xFF, which never displays the reset bit.
	for(uint uPort = 0; !pPci && !bFound && gIsaPorts[uPort]; uPort++)
	{
		if(inportb(gIsaPorts[uPort] + 0x07) != 0xFF)
		{
			bFound = Detect(gIsaPorts[uPort]);
		}
		pDevice->sName = "NE2000 (ISA)";
	}
	if(!bFound)
	{
		return false;
	}

	StartCard();
	memcpy(pDevice->uMac, gMac, 6);
	pDevice->uIOBase = gBase;
	pDevice->uIrq = pPci ? PCI::Irq(pPci) : FindIsaIrq();
	pDevice->EnableInterrupts = NE2000EnableInterrupts;
	pDevice->Acknowledge = NE2000Acknowledge;
	pDevice->Send = NE2000Send;
	pDevice->Receive = NE2000Receive;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
