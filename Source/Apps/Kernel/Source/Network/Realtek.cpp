////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _REALTEK_CPP_
#define _REALTEK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The rings of the Realtek 8111 and 8125. See Realtek.h.

    A descriptor has the address of a buffer and a status. While DESC_OWN is set, it belongs to the card, which clears the bit
        when it has sent the frame or received one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Drivers/Timer.H"

#include "NetDevice.h"
#include "Realtek.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DESC_OWN			(1u << 31)
#define DESC_END_OF_RING	(1u << 30)
#define DESC_FIRST			(1u << 29)
#define DESC_LAST			(1u << 28)
#define DESC_RX_ERROR		(1u << 21)
#define DESC_RX_LENGTH		0x3FFFu		//With the CRC.
#define CRC_SIZE			4

#define RX_COUNT			256			//A frame that finds the ring full is lost.
#define TX_COUNT			64
#define BUFFER_SIZE			REALTEK_BUFFER_SIZE
#define RING_ALIGN			256
#define TX_MAX_WAIT			5000		//Microseconds for a place in the ring.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The compiler may not move reads and writes of memory over this. The processor does not do that with those that matter here.
static inline void KeepOrder(void)
{
	asm volatile("" : : : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RealtekRings::Allocate(void)
{
	byte *pRings = (byte *)calloc((RX_COUNT + TX_COUNT) * sizeof(REALTEKDESC) + RING_ALIGN, 1);
	pRxBuffers = (byte *)malloc(RX_COUNT * BUFFER_SIZE);
	pTxBuffers = (byte *)malloc(TX_COUNT * BUFFER_SIZE);
	if(!pRings || !pRxBuffers || !pTxBuffers || (DeviceAddress(pRxBuffers) & 7))
	{
		return false;
	}
	pRings += (RING_ALIGN - DeviceAddress(pRings) % RING_ALIGN) % RING_ALIGN;
	pRx = (REALTEKDESC *)pRings;
	pTx = pRx + RX_COUNT; //RX_COUNT * 16 is a multiple of RING_ALIGN.
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint RealtekRings::TxAddress(void)
{
	return DeviceAddress(pTx);
}

uint RealtekRings::RxAddress(void)
{
	return DeviceAddress(pRx);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives a descriptor to the card, to receive a frame.
void RealtekRings::GiveRx(uint uDesc)
{
	pRx[uDesc].uVlan = 0;
	KeepOrder();
	pRx[uDesc].uStatus = DESC_OWN | ((uDesc == RX_COUNT - 1) ? DESC_END_OF_RING : 0) | BUFFER_SIZE;
}

void RealtekRings::Empty(void)
{
	for(uint uDesc = 0; uDesc < RX_COUNT; uDesc++)
	{
		pRx[uDesc].uAddressLow = DeviceAddress(pRxBuffers + uDesc * BUFFER_SIZE);
		pRx[uDesc].uAddressHigh = 0;
		this->GiveRx(uDesc);
	}
	for(uint uDesc = 0; uDesc < TX_COUNT; uDesc++)
	{
		pTx[uDesc].uStatus = (uDesc == TX_COUNT - 1) ? DESC_END_OF_RING : 0;
		pTx[uDesc].uVlan = 0;
		pTx[uDesc].uAddressLow = DeviceAddress(pTxBuffers + uDesc * BUFFER_SIZE);
		pTx[uDesc].uAddressHigh = 0;
	}
	uRxNext = 0;
	uTxNext = 0;
	KeepOrder();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RealtekRings::IsSending(void)
{
	return (pTx[(uTxNext + TX_COUNT - 1) % TX_COUNT].uStatus & DESC_OWN) != 0;
}

bool RealtekRings::Send(const byte *pFrame, uint uLength, void (*pPoll)(void), bool (*pHasLink)(void))
{
	REALTEKDESC *pDesc = &pTx[uTxNext];
	if(uLength > ETH_MAX_FRAME)
	{
		return false;
	}
	if(pDesc->uStatus & DESC_OWN) //The ring is full.
	{
		const ui64 uStart = GetMicroseconds();
		while(pDesc->uStatus & DESC_OWN)
		{
			if(!pHasLink() || GetMicroseconds() - uStart > TX_MAX_WAIT)
			{
				return false; //No cable, or it is stuck.
			}
			pPoll(); //The card can have missed the last one.
		}
	}

	byte *pBuffer = pTxBuffers + uTxNext * BUFFER_SIZE;
	memcpy(pBuffer, pFrame, uLength);
	if(uLength < ETH_MIN_FRAME)
	{
		memset(pBuffer + uLength, 0, ETH_MIN_FRAME - uLength);
		uLength = ETH_MIN_FRAME;
	}
	KeepOrder();
	pDesc->uStatus = DESC_OWN | DESC_FIRST | DESC_LAST | ((uTxNext == TX_COUNT - 1) ? DESC_END_OF_RING : 0) | uLength;
	KeepOrder();
	uTxNext = (uTxNext + 1) % TX_COUNT;
	pPoll();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint RealtekRings::Receive(byte *pOut)
{
	for(uint uTry = 0; uTry < RX_COUNT; uTry++)
	{
		const uint uDesc = uRxNext;
		const uint uStatus = pRx[uDesc].uStatus;
		if(uStatus & DESC_OWN)
		{
			return 0;
		}
		KeepOrder();

		const uint uLength = uStatus & DESC_RX_LENGTH;
		const bool bWhole = (uStatus & (DESC_FIRST | DESC_LAST)) == (DESC_FIRST | DESC_LAST);
		const bool bGood = bWhole && !(uStatus & DESC_RX_ERROR) && uLength >= 14 + CRC_SIZE && uLength <= ETH_MAX_FRAME + CRC_SIZE;
		if(bGood)
		{
			memcpy(pOut, pRxBuffers + uDesc * BUFFER_SIZE, uLength - CRC_SIZE);
		}
		KeepOrder();
		this->GiveRx(uDesc);
		uRxNext = (uDesc + 1) % RX_COUNT;
		if(bGood)
		{
			return uLength - CRC_SIZE;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
