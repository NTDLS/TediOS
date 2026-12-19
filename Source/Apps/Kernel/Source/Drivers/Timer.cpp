////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TIMER_C_
#define _TIMER_C_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The system timer (IRQ0). It interrupts every millisecond and wakes the threads whose wait is over.

    The time itself comes from the time stamp counter of the CPU, which counts at a fixed rate that is measured against
        the timer chip at the start. Counting the interrupts is not enough: Hyper-V delivers only about one in ten of them
        while the CPU halts. Counting them is only the fallback for a CPU without a time stamp counter.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Timer.H"
#include "PS2Controller.h"

#include "../Core/IRQ.H"
#include "../Core/Ports.h"
#include "../Core/Scheduler.h"
#include "../Core/System.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TIMER_COUNTER		0x40
#define TIMER_COMMAND		0x43
#define TIMER_DIVISOR		1193	//1,193,182 counts per second: 1,000.15 interrupts per second.
#define PS2_POLL_INTERVAL	10		//Milliseconds.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static volatile uint guInterrupts = 0;	//Changed by the interrupt, while other code waits for it.
static uint guTscPerMs = 0;				//0 without a time stamp counter.
static uint guBaseLow, guBaseHigh;		//The counter at millisecond guBaseMs.
static uint guBaseMs;

static void ReadTsc(uint *pLow, uint *pHigh)
{
	__asm__ __volatile__ ("rdtsc" : "=a" (*pLow), "=d" (*pHigh));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint GetTickCount(void)
{
	if(!guTscPerMs)
	{
		return guInterrupts;
	}

	const uint uFlags = Irq_Save();
	uint uLow, uHigh;
	ReadTsc(&uLow, &uHigh);
	const uint uBorrow = (uLow < guBaseLow) ? 1 : 0;
	uLow -= guBaseLow;
	uHigh -= guBaseHigh + uBorrow;

	//The division below only works while the result fits in 32 bits. Every 2^30 milliseconds (12 days), move the base.
	if(uHigh >= (guTscPerMs >> 2))
	{
		const uint uStepLow = guTscPerMs << 30;	//2^30 milliseconds of counts.
		const uint uStepHigh = guTscPerMs >> 2;
		const uint uCarry = (guBaseLow + uStepLow < guBaseLow) ? 1 : 0;
		guBaseLow += uStepLow;
		guBaseHigh += uStepHigh + uCarry;
		guBaseMs += 1ul << 30;
		const uint uBorrow2 = (uLow < uStepLow) ? 1 : 0;
		uLow -= uStepLow;
		uHigh -= uStepHigh + uBorrow2;
	}

	uint uMs, uRemainder;
	__asm__ ("divl %4" : "=a" (uMs), "=d" (uRemainder) : "a" (uLow), "d" (uHigh), "rm" (guTscPerMs));
	const uint uResult = guBaseMs + uMs;
	Irq_Restore(uFlags);
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TimerHandler(struct regs *r)
{
	guInterrupts++;
	if(guInterrupts % PS2_POLL_INTERVAL == 0)
	{
		PS2->HandleInterrupt(); //In case its own interrupt got lost.
	}
	Scheduler::Tick();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reads the counter of the timer chip. It counts down from TIMER_DIVISOR to 1, then causes an interrupt and starts again.
static ushort ReadCounter(void)
{
	const uint uFlags = Irq_Save();
	outportb(TIMER_COMMAND, 0x00); //Hold the value of counter 0, so that both halves belong together.
	const byte uLow = inportb(TIMER_COUNTER);
	const byte uHigh = inportb(TIMER_COUNTER);
	Irq_Restore(uFlags);
	return (uHigh << 8) | uLow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Waits for at least the given time by following the counter of the timer chip, so it also works with interrupts off.
*/
void Delay(uint uMilliSeconds)
{
	ushort uPrevious = ReadCounter();
	for(; uMilliSeconds > 0; uMilliSeconds--)
	{
		uint uCounts = 0;
		while(uCounts < TIMER_DIVISOR)
		{
			const ushort uCurrent = ReadCounter();
			uCounts += (uCurrent <= uPrevious) ? uPrevious - uCurrent : uPrevious + TIMER_DIVISOR - uCurrent;
			uPrevious = uCurrent;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Sleep(uint uMilliSeconds)
{
	if(Scheduler::CanWait())
	{
		(void)Scheduler::Sleep(uMilliSeconds, false);
	}
	else{
		Delay(uMilliSeconds);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Timer_SetBiosRate(bool bBios)
{
	if(bBios)
	{
		outportb(TIMER_COMMAND, 0x36); //Mode 3 (square wave) with 65536 counts, as the BIOS sets it.
		outportb(TIMER_COUNTER, 0);
		outportb(TIMER_COUNTER, 0);
	}
	else{
		//Counter 0 in mode 2 (rate generator), which counts in steps of 1 as Delay() expects.
		outportb(TIMER_COMMAND, 0x34);
		outportb(TIMER_COUNTER, TIMER_DIVISOR & 0xFF);
		outportb(TIMER_COUNTER, TIMER_DIVISOR >> 8);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Timer_Install(void)
{
	Timer_SetBiosRate(false);

	//Measure the time stamp counter over 50 milliseconds of the timer chip, if the CPU has one (CPUID 1, EDX bit 4).
	uint uFlagsBefore, uFlagsAfter;
	__asm__ __volatile__ ("pushfl; popl %0; movl %0, %1; xorl $0x200000, %1; pushl %1; popfl; pushfl; popl %1; pushl %0; popfl"
		: "=&r" (uFlagsBefore), "=&r" (uFlagsAfter));
	if((uFlagsBefore ^ uFlagsAfter) & 0x200000) //CPUID exists.
	{
		uint uA = 1, uB, uC, uD;
		__asm__ __volatile__ ("cpuid" : "+a" (uA), "=b" (uB), "=c" (uC), "=d" (uD));
		if(uD & 0x10)
		{
			const uint uFlags = Irq_Save();
			uint uLow1, uHigh1, uLow2, uHigh2;
			ReadTsc(&uLow1, &uHigh1);
			Delay(50);
			ReadTsc(&uLow2, &uHigh2);
			Irq_Restore(uFlags);
			const uint uCounts = uLow2 - uLow1; //Fits easily: 50 ms at 10 GHz is 500 million.
			if(uCounts >= 50 * 1000)
			{
				guTscPerMs = uCounts / 50;
				guBaseLow = uLow2;
				guBaseHigh = uHigh2;
				guBaseMs = 0;
			}
		}
	}

	IRQ_Install_Handler(0, TimerHandler);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
