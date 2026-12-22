////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CPUINFO_ENTRY_CPP_
#define _CPUINFO_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Displays how busy the CPUs are, and which of them handles the interrupts of which device.

        CPUINFO                     Displays the CPUs and the interrupts since TediOS started.
        CPUINFO /MOVE irq cpu       That CPU handles the interrupts of the device from now on, until TediOS starts again.
        CPUINFO /SHUFFLE seconds    Moves all interrupts that can move, again and again. A test: everything has to go on working.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MEASURE_TIME	500		//Milliseconds, for how busy the CPUs are.
#define SHUFFLE_PAUSE	5		//Milliseconds between two rounds.
#define COUNTS_PER_LINE	4

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ShowCpus(uint uCpus)
{
	static SYSCPUINFO Before[SYSINTERRUPT_CPUS], After[SYSINTERRUPT_CPUS];
	(void)GetCpuInfo(Before, SYSINTERRUPT_CPUS);
	Sleep(MEASURE_TIME);
	(void)GetCpuInfo(After, SYSINTERRUPT_CPUS);
	printf("\n");
	for(uint uCpu = 0; uCpu < uCpus; uCpu++)
	{
		const uint uTime = After[uCpu].uTime - Before[uCpu].uTime;
		const uint uIdle = After[uCpu].uIdleTime - Before[uCpu].uIdleTime;
		const uint uBusy = (uTime && uIdle < uTime) ? (uTime - uIdle) * 100 / uTime : 0;
		printf("CPU %-2u  %3u%% busy\n", uCpu, uBusy);
	}
}

static void ShowInterrupts(uint uCpus)
{
	printf("\nInterrupt            IRQ  Goes to  Arrived, as CPU:count\n");
	SYSINTERRUPTINFO Info;
	for(uint uIndex = 0; GetInterruptInfo(uIndex, &Info); uIndex++)
	{
		char sIrq[8] = "-", sCpu[12] = "-";
		if(Info.iIrq >= 0)
		{
			snprintf(sIrq, sizeof(sIrq), "%d", Info.iIrq);
		}
		if(Info.iCpu >= 0)
		{
			snprintf(sCpu, sizeof(sCpu), "CPU %d%s", Info.iCpu, Info.bCanMove ? "" : "*");
		}
		printf("%-20s %3s  %-7s ", Info.sName, sIrq, sCpu);
		uint uDisplayed = 0;
		for(uint uCpu = 0; uCpu < uCpus; uCpu++)
		{
			if(!Info.uCounts[uCpu])
			{
				continue;
			}
			if(uDisplayed && uDisplayed % COUNTS_PER_LINE == 0)
			{
				printf("\n%-34s", "");
			}
			printf(" %u:%u", uCpu, Info.uCounts[uCpu]);
			uDisplayed++;
		}
		printf("\n");
	}
	printf("* can not be moved\n");
}

static int Move(uint uIrq, uint uCpu)
{
	if(!SetInterruptCpu(uIrq, uCpu))
	{
		printf("IRQ %u can not go to CPU %u.\n", uIrq, uCpu);
		return 1;
	}
	printf("CPU %u handles IRQ %u now.\n", uCpu, uIrq);
	return 0;
}

//Afterwards the interrupts go where they went before.
static int Shuffle(uint uSeconds, uint uCpus)
{
	int iBefore[16];
	SYSINTERRUPTINFO Info;
	for(uint uIrq = 0; uIrq < 16; uIrq++)
	{
		iBefore[uIrq] = -1;
	}
	for(uint uIndex = 0; GetInterruptInfo(uIndex, &Info); uIndex++)
	{
		if(Info.bCanMove)
		{
			iBefore[Info.iIrq] = Info.iCpu;
		}
	}

	uint uMoves = 0, uFailed = 0, uRound = 0;
	const uint uStart = GetTickCount();
	while(GetTickCount() - uStart < uSeconds * 1000)
	{
		uRound++;
		for(uint uIrq = 0; uIrq < 16; uIrq++)
		{
			if(iBefore[uIrq] >= 0)
			{
				uMoves++;
				uFailed += SetInterruptCpu(uIrq, (uRound + uIrq) % uCpus) ? 0 : 1;
			}
		}
		Sleep(SHUFFLE_PAUSE);
	}
	for(uint uIrq = 0; uIrq < 16; uIrq++)
	{
		if(iBefore[uIrq] >= 0)
		{
			(void)SetInterruptCpu(uIrq, (uint)iBefore[uIrq]);
		}
	}
	printf("Moved interrupts %u times, %u failed.\n", uMoves, uFailed);
	return uFailed ? 1 : 0;
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	const uint uCount = GetCpuCount();
	const uint uCpus = uCount < SYSINTERRUPT_CPUS ? uCount : SYSINTERRUPT_CPUS;
	char sCommand[16], sFirst[16], sSecond[16];
	if(!NextArgument(&sArguments, sCommand, sizeof(sCommand)))
	{
		ShowCpus(uCpus);
		ShowInterrupts(uCpus);
		return 0;
	}
	const bool bFirst = NextArgument(&sArguments, sFirst, sizeof(sFirst)) && isdigit(sFirst[0]);
	const bool bSecond = bFirst && NextArgument(&sArguments, sSecond, sizeof(sSecond)) && isdigit(sSecond[0]);
	if(!strcmpi(sCommand, "/MOVE") && bSecond)
	{
		return Move((uint)atoi(sFirst), (uint)atoi(sSecond));
	}
	if(!strcmpi(sCommand, "/SHUFFLE") && bFirst)
	{
		return Shuffle((uint)atoi(sFirst), uCpus);
	}
	printf("CPUINFO [/MOVE irq cpu | /SHUFFLE seconds]\n");
	return 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
