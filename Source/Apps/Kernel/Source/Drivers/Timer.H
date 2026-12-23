////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TIMER_H_
#define _TIMER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The system timer (IRQ0), 1,000 times a second, and the time.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TimerHandler(struct regs *r);
bool Timer_Install();
//Turns the interrupts of the CPU on, and checks that the ones of the timer chip arrive. Newer PCs can be without it: then the local APIC interrupts in its place.
bool Timer_Start(void);
bool Timer_IsApic(void);			//Is it like that?
void Timer_Tick(void);				//Every millisecond, from either of them.
uint GetTickCount(void);			//Milliseconds since the start. Starts over after 49 days, compare differences.
ui64 GetMicroseconds(void);		//Since the start, 64 bits, with the resolution of the time stamp counter. Only differences mean anything.
uint MicrosecondsUntil(uint uTick);	//Until GetTickCount() returns this value. 0 if it already did, and never more than a second.
void Sleep(uint uMilliSeconds);		//Waits for at least this time, and lets other threads run meanwhile when it can.
void Delay(uint uMilliSeconds);		//Waits for at least this time without letting anything else run.
void Timer_SetBiosRate(bool bBios);	//18.2 times a second as the BIOS has it, or back to 1,000. For BIOS.cpp.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
