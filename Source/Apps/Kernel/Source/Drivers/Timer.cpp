////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TIMER_C_
#define _TIMER_C_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The system timer (IRQ0). It interrupts every millisecond and wakes the threads whose wait is over. Hyper-V delivers only
        about one in ten of these interrupts while the CPU halts, so the scheduler also sets an alarm for the next thread,
        see Smp::SetAlarm().

    The time itself comes from the time stamp counter of the CPU, which counts at a fixed rate that is measured against
        the timer chip at the start. If that is missing, the loader for UEFI has measured it. Counting the interrupts is only the fallback for a CPU without a time stamp counter.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Timer.H"
#include "PS2Controller.h"
#include "SerialPort.h"
#include "../USB/UsbInput.h"

#include "../Core/Efi.h"
#include "../Core/IRQ.H"
#include "../Core/Ports.h"
#include "../Core/Scheduler.h"
#include "../Core/Smp.h"
#include "../Core/System.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TIMER_COUNTER		0x40
#define TIMER_COMMAND		0x43
#define TIMER_DIVISOR		1193	//1,193,182 counts per second: 1,000.15 interrupts per second.
#define PS2_POLL_INTERVAL	10		//Milliseconds.
#define CHECK_TIME			100		//Milliseconds that the first interrupt gets.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static volatile uint guInterrupts = 0;	//Changed by the interrupt, while other code waits for it.
static uint guTscPerMs = 0;				//0 without a time stamp counter.
static bool gApicTimer;				//There are no interrupts of the timer chip.
static ui64 guStartTsc;				//The counter when the time started: GetMicroseconds() counts from it, and never wraps.

static void ReadTsc(uint *pLow, uint *pHigh)
{
	__asm__ __volatile__ ("rdtsc" : "=a" (*pLow), "=d" (*pHigh));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The milliseconds since the start, and how much of the next one has passed, in counts of the time stamp counter. Only with one. It changes
//	nothing, so every CPU can call it at any time.
static uint ReadTime(uint *pCounts)
{
	uint uLow, uHigh;
	ReadTsc(&uLow, &uHigh);
	const ui64 uCounts = (((ui64)uHigh << 32) | uLow) - guStartTsc;
	*pCounts = (uint)(uCounts % guTscPerMs);
	return (uint)(uCounts / guTscPerMs);
}

uint GetTickCount(void)
{
	uint uCounts;
	return guTscPerMs ? ReadTime(&uCounts) : guInterrupts;
}

//Microseconds since the start, from the counter itself: for what is shorter than a millisecond, like how long a thread ran. It
//	does not wrap in any time that matters, so differences are right at any distance.
ui64 GetMicroseconds(void)
{
	if(!guTscPerMs)
	{
		return (ui64)guInterrupts * 1000;
	}
	uint uLow, uHigh;
	ReadTsc(&uLow, &uHigh);
	const ui64 uCounts = (((ui64)uHigh << 32) | uLow) - guStartTsc;
	return uCounts / guTscPerMs * 1000 + uCounts % guTscPerMs * 1000 / guTscPerMs;
}

uint MicrosecondsUntil(uint uTick)
{
	uint uCounts = 0;
	const int iLeft = (int)(uTick - (guTscPerMs ? ReadTime(&uCounts) : guInterrupts));
	if(iLeft <= 0)
	{
		return 0;
	}
	if(iLeft > 1000)
	{
		return 1000000;
	}
	const uint uPassed = guTscPerMs ? (uint)((ui64)uCounts * 1000 / guTscPerMs) : 0; //Rounded down, so that it is not too early.
	return (uint)iLeft * 1000 - uPassed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Timer_Tick(void)
{
	guInterrupts++;
	if(guInterrupts % PS2_POLL_INTERVAL == 0)
	{
		PS2->HandleInterrupt(); //In case its own interrupt got lost.
		UsbInput::Tick();
	}
	Scheduler::Tick();
}

void TimerHandler(struct regs *r)
{
	Timer_Tick();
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
    Waits for at least the given time by following a counter, so it also works with interrupts off: the time stamp counter, or the one of the
        timer chip until that is known.
*/
void Delay(uint uMilliSeconds)
{
	if(guTscPerMs)
	{
		const ui64 uStart = GetMicroseconds();
		while(GetMicroseconds() - uStart <= (ui64)uMilliSeconds * 1000)
		{
			__asm__ __volatile__ ("pause");
		}
		return;
	}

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

	const BOOTEFI *pEfi = Efi::Info();
	if(pEfi && pEfi->uCountsPerMs >= 1000)
	{
		//Measured with the clock of the firmware. The timer chip can be missing, and waiting for it would never end.
		uint uLow, uHigh;
		ReadTsc(&uLow, &uHigh);
		guStartTsc = ((ui64)uHigh << 32) | uLow;
		guTscPerMs = pEfi->uCountsPerMs;
		IRQ_Install_Handler(0, "Timer", TimerHandler, false);
		return true;
	}

	//Measure the time stamp counter over 50 milliseconds of the timer chip, if the CPU has one (CPUID 1, EDX bit 4).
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
			guStartTsc = ((ui64)uHigh2 << 32) | uLow2;
		}
	}

	IRQ_Install_Handler(0, "Timer", TimerHandler, false); //The scheduler and the keyboard have their own locks.
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Timer_Start(void)
{
	StartInterrupts();
	if(!guTscPerMs)
	{
		return true; //There is no other clock to check it with.
	}
	const ui64 uStart = GetMicroseconds();
	while(!guInterrupts)
	{
		if(GetMicroseconds() - uStart > CHECK_TIME * 1000)
		{
			Serial->Log("Timer: no interrupts of the timer chip, the local APIC takes over");
			gApicTimer = true;
			return Smp::StartTicking();
		}
		__asm__ __volatile__ ("pause");
	}
	return true;
}

bool Timer_IsApic(void)
{
	return gApicTimer;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
