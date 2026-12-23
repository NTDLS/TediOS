////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _INTEL_CPP_
#define _INTEL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The common part of the drivers for the Intel I217 to I219, the I225 and the I226. See Intel.h.

    The card owns the descriptors from its head to the one before its tail. When it is done with one, it sets a bit in it. For a
        received frame it also overwrites the address of the buffer, so that has to be written again each time. This is the
        "extended" descriptor of the I217 and the "advanced" one of the I225, which are the same here.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Drivers/Timer.H"

#include "Intel.h"
#include "NetDevice.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MDIC_WRITE			(1u << 26)
#define MDIC_READ			(1u << 27)
#define MDIC_READY			(1u << 28)
#define MDIC_ERROR			(1u << 30)
#define MDIC_REGISTER		(31u << 16)

#define RX_DONE				(1u << 0)
#define RX_END_OF_FRAME		(1u << 1)
#define RX_ERROR			((1u << 31) | (0x17u << 24))	//Damaged, in any way. Not the checksums of IP and TCP.
#define TX_DONE				(1u << 0)

#define RX_COUNT			256		//Ring sizes must make multiples of 128 bytes.
#define TX_COUNT			64
#define BUFFER_SIZE			2048	//What RCTL selects with its size bits at 0.
#define RING_ALIGN			128
#define RX_GIVE_BACK		16		//Descriptors at once, because telling the card takes longer than all the rest.
#define TX_MAX_WAIT			5000	//Microseconds for a place in the ring.
#define TX_STUCK			2000000	//Microseconds.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The compiler may not move reads and writes of memory over this. The processor does not do that with those that matter here.
static inline void KeepOrder(void)
{
	asm volatile("" : : : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IntelCard::Map(const PCIDEVICE *pPci, const ushort *pPages)
{
	const uintptr_t uAddress = PCI::MemoryBase(pPci);
	if(!uAddress)
	{
		return false;
	}
	for(; *pPages != 0xFFFF; pPages++)
	{
		if(!Paging_MapRegisters(uAddress + *pPages))
		{
			return false;
		}
	}
	pRegisters = (volatile byte *)RegistersToPointer(uAddress);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint IntelCard::Read(uint uRegister)
{
	return *(volatile uint *)(pRegisters + uRegister);
}

void IntelCard::Write(uint uRegister, uint uValue)
{
	*(volatile uint *)(pRegisters + uRegister) = uValue;
}

void IntelCard::Change(uint uRegister, uint uMask, uint uBits)
{
	this->Write(uRegister, (this->Read(uRegister) & ~uMask) | uBits);
}

void IntelCard::Set(uint uRegister, uint uBits)
{
	this->Change(uRegister, 0, uBits);
}

void IntelCard::Clear(uint uRegister, uint uBits)
{
	this->Change(uRegister, uBits, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IntelCard::Pause(uint uMicroseconds)
{
	const ui64 uStart = GetMicroseconds();
	while(GetMicroseconds() - uStart < uMicroseconds);
}

bool IntelCard::WaitBits(uint uRegister, uint uBits, bool bSet, uint uMilliSeconds)
{
	const ui64 uStart = GetMicroseconds();
	for(;;)
	{
		if((this->Read(uRegister) & uBits) == (bSet ? uBits : 0))
		{
			return true;
		}
		if(GetMicroseconds() - uStart > uMilliSeconds * 1000)
		{
			return false;
		}
		this->Pause(5); //Not faster, the firmware can need the same registers.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Lets the card talk to the PHY, which takes about 50 microseconds.
bool IntelCard::AccessPhy(uint uCommand, ushort *pOut)
{
	this->Write(REG_MDIC, uCommand);
	(void)this->WaitBits(REG_MDIC, MDIC_READY, true, 100);
	const uint uValue = this->Read(REG_MDIC);
	if(!(uValue & MDIC_READY) || (uValue & MDIC_ERROR) || ((uValue ^ uCommand) & MDIC_REGISTER))
	{
		return false;
	}
	*pOut = uValue & 0xFFFF;
	return true;
}

bool IntelCard::ReadPhy(uint uAddress, uint uRegister, ushort *pOut)
{
	return this->AccessPhy(MDIC_READ | (uAddress << 21) | (uRegister << 16), pOut);
}

bool IntelCard::WritePhy(uint uAddress, uint uRegister, ushort uValue)
{
	return this->AccessPhy(MDIC_WRITE | (uAddress << 21) | (uRegister << 16) | uValue, &uValue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IntelCard::Stop(void)
{
	this->Set(REG_CTRL, CTRL_MASTER_DISABLE); //No more access to memory. A reset in the middle of one can stop the whole bus.
	(void)this->WaitBits(REG_STATUS, STATUS_MASTER, false, 80);
	this->Write(REG_RCTL, 0);
	this->Write(REG_TCTL, TCTL_PAD);
	(void)this->Read(REG_STATUS); //A write can arrive later, but not after this.
	Delay(10);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IntelCard::ReadMacAddress(byte *pOut)
{
	const uint uLow = this->Read(REG_RAL);
	const uint uHigh = this->Read(REG_RAH);
	for(uint uByte = 0; uByte < 6; uByte++)
	{
		pOut[uByte] = ((uByte < 4) ? uLow >> (uByte * 8) : uHigh >> ((uByte - 4) * 8)) & 0xFF;
	}
	return (uLow || (uHigh & 0xFFFF)) && !(pOut[0] & 1); //Not a group address.
}

void IntelCard::SetFilter(const byte *pMac, uint uMulticastRegisters)
{
	this->Write(REG_RAL, pMac[0] | ((uint)pMac[1] << 8) | ((uint)pMac[2] << 16) | ((uint)pMac[3] << 24));
	(void)this->Read(REG_STATUS);
	this->Write(REG_RAH, pMac[4] | ((uint)pMac[5] << 8) | RAH_VALID);
	for(uint uEntry = 0; uEntry < uMulticastRegisters; uEntry++)
	{
		this->Write(REG_MTA + uEntry * 4, 0);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IntelCard::Allocate(uint uCommand)
{
	byte *pRings = (byte *)calloc((RX_COUNT + TX_COUNT) * sizeof(INTELDESC) + RING_ALIGN, 1);
	pRxBuffers = (byte *)malloc(RX_COUNT * BUFFER_SIZE);
	pTxBuffers = (byte *)malloc(TX_COUNT * BUFFER_SIZE);
	if(!pRings || !pRxBuffers || !pTxBuffers || (DeviceAddress(pRxBuffers) & 7))
	{
		return false;
	}
	pRings += (RING_ALIGN - DeviceAddress(pRings) % RING_ALIGN) % RING_ALIGN;
	pRx = (INTELDESC *)pRings;
	pTx = pRx + RX_COUNT; //RX_COUNT * 16 is a multiple of RING_ALIGN.
	uTxCommand = uCommand | TX_END_OF_FRAME | TX_ADD_CRC | TX_REPORT;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes a descriptor ready to receive a frame.
void IntelCard::GiveRx(uint uDesc)
{
	pRx[uDesc].uWords[0] = DeviceAddress(pRxBuffers + uDesc * BUFFER_SIZE);
	pRx[uDesc].uWords[1] = 0;
	pRx[uDesc].uWords[2] = 0; //Not done.
	pRx[uDesc].uWords[3] = 0;
}

void IntelCard::StartRings(void)
{
	for(uint uDesc = 0; uDesc < RX_COUNT; uDesc++)
	{
		this->GiveRx(uDesc);
	}
	for(uint uDesc = 0; uDesc < TX_COUNT; uDesc++)
	{
		pTx[uDesc].uWords[0] = DeviceAddress(pTxBuffers + uDesc * BUFFER_SIZE);
		pTx[uDesc].uWords[1] = 0;
		pTx[uDesc].uWords[2] = 0;
		pTx[uDesc].uWords[3] = TX_DONE; //Free.
	}
	uRxNext = 0;
	uTxNext = 0;
	uTxOldest = 0;
	uTxProgress = GetMicroseconds();
	KeepOrder();

	this->Write(REG_RDBAL, DeviceAddress(pRx));
	this->Write(REG_RDBAH, 0);
	this->Write(REG_RDLEN, RX_COUNT * sizeof(INTELDESC));
	this->Write(REG_RDH, 0);
	this->Write(REG_RDT, 0); //Nothing yet, see StartRx().
	this->Write(REG_TDBAL, DeviceAddress(pTx));
	this->Write(REG_TDBAH, 0);
	this->Write(REG_TDLEN, TX_COUNT * sizeof(INTELDESC));
	this->Write(REG_TDH, 0);
	this->Write(REG_TDT, 0);
}

void IntelCard::StartRx(void)
{
	KeepOrder();
	this->Write(REG_RDT, RX_COUNT - 1); //One stays free, else the ring looks empty.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IntelCard::SendNothing(void)
{
	INTELDESC *pDesc = &pTx[uTxNext];
	pDesc->uWords[0] = DeviceAddress(pTx); //Any memory.
	pDesc->uWords[1] = 0;
	pDesc->uWords[3] = 0;
	pDesc->uWords[2] = TX_ADD_CRC | 512;
	KeepOrder();
	uTxNext = (uTxNext + 1) % TX_COUNT;
	this->Write(REG_TDT, uTxNext);
}

bool IntelCard::Send(const byte *pFrame, uint uLength)
{
	const uint uNext = (uTxNext + 1) % TX_COUNT;
	if(uLength > ETH_MAX_FRAME)
	{
		return false;
	}
	//One descriptor always stays free, else the ring looks empty to the card.
	if(!(pTx[uNext].uWords[3] & TX_DONE))
	{
		const ui64 uStart = GetMicroseconds();
		while(!(pTx[uNext].uWords[3] & TX_DONE))
		{
			if(!(this->Read(REG_STATUS) & STATUS_LINK) || GetMicroseconds() - uStart > TX_MAX_WAIT)
			{
				return false; //No cable, or it is stuck.
			}
		}
	}

	byte *pBuffer = pTxBuffers + uTxNext * BUFFER_SIZE;
	memcpy(pBuffer, pFrame, uLength);
	if(uLength < ETH_MIN_FRAME)
	{
		memset(pBuffer + uLength, 0, ETH_MIN_FRAME - uLength);
		uLength = ETH_MIN_FRAME;
	}
	INTELDESC *pDesc = &pTx[uTxNext];
	pDesc->uWords[3] = (uTxCommand & TX_ADVANCED) ? uLength << 14 : 0; //Not done.
	pDesc->uWords[2] = uTxCommand | uLength;
	KeepOrder();
	uTxNext = uNext;
	this->Write(REG_TDT, uTxNext);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint IntelCard::Receive(byte *pOut)
{
	for(uint uTry = 0; uTry < RX_COUNT; uTry++)
	{
		const uint uDesc = uRxNext;
		const uint uStatus = pRx[uDesc].uWords[2];
		if(!(uStatus & RX_DONE))
		{
			return 0;
		}
		KeepOrder();

		const uint uLength = pRx[uDesc].uWords[3] & 0xFFFF; //Without the CRC.
		const bool bGood = (uStatus & RX_END_OF_FRAME) && !(uStatus & RX_ERROR) && uLength >= 14 && uLength <= ETH_MAX_FRAME;
		if(bGood)
		{
			memcpy(pOut, pRxBuffers + uDesc * BUFFER_SIZE, uLength);
		}
		KeepOrder();
		this->GiveRx(uDesc);
		uRxNext = (uDesc + 1) % RX_COUNT;
		if(uRxNext % RX_GIVE_BACK == 0)
		{
			KeepOrder();
			this->Write(REG_RDT, uDesc);
		}
		if(bGood)
		{
			return uLength;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IntelCard::IsStuck(void)
{
	//Backwards from the newest one. Going on from the last answer would be wrong when a whole ring of frames was sent since then.
	uint uOldest = uTxNext;
	for(uint uDesc = (uTxNext + TX_COUNT - 1) % TX_COUNT; !(pTx[uDesc].uWords[3] & TX_DONE) && uDesc != uTxNext;)
	{
		uOldest = uDesc;
		uDesc = (uDesc + TX_COUNT - 1) % TX_COUNT;
	}
	const bool bMoved = (uOldest != uTxOldest);
	uTxOldest = uOldest;
	if(bMoved || uOldest == uTxNext || !(this->Read(REG_STATUS) & STATUS_LINK))
	{
		uTxProgress = GetMicroseconds();
		return false;
	}
	return GetMicroseconds() - uTxProgress > TX_STUCK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
