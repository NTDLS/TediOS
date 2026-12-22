////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Identifies the processor with the CPUID instruction, and enables or disables its floating point unit.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Processor.h"

#include "../../../../Common/stdlib.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MSR_PAGE_ATTRIBUTES	0x277
#define PAT_WRITE_COMBINING	0x01u

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Processor gCPU;
Processor *CPU = (Processor *)&gCPU;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Processor::Initialize(BootStatusMsg bsm)
{
    char sText[255];

    //bsm(BMS_VERBOSE, "Nothing to see here...");
	this->EnableFPU();
	this->EnableWriteCombining();

	CPUINFO *cpuInfo = this->Identify();
    snprintf(sText, sizeof(sText), "%s, family: %d, model: %d, stepping: %d", cpuInfo->sVendor, cpuInfo->uFamily, cpuInfo->uModel, cpuInfo->uStepping);
    bsm(BMS_VERBOSE, sText);

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Processor::EnableFPU(void)
{
	uintptr_t uControl;
	__asm__ volatile ("movq %%cr0, %0" : "=r" (uControl));
	__asm__ volatile ("movq %0, %%cr0; fninit" : : "r" (uControl & ~(uintptr_t)0x08u)); //TS off, and the FPU in a known state.

	//Processes may use SSE once CR4.OSFXSR says that the kernel saves its registers, see Scheduler.cpp. The other CPUs start with
	//	the same CR4.
	__asm__ volatile ("movq %%cr4, %0" : "=r" (uControl));
	__asm__ volatile ("movq %0, %%cr4" : : "r" (uControl | 0x200u));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The page attribute table says what the cache flags of a page mean. Its entry 1, pages with only PAGE_WRITE_THROUGH, becomes
//	write combining: the CPU collects what is written and sends it in blocks of 64 bytes, instead of every 4 bytes on their own.
//	Without the table, these pages are as slow as before.
void Processor::EnableWriteCombining(void)
{
	cpu_info_t info;
	cpuid_feature_info Features;
	this->ID(1, &info);
	Features.word = info.cpuid_edx;
	if(!Features.bits.pat)
	{
		return;
	}
	uint uLow, uHigh;
	__asm__ volatile ("rdmsr" : "=a" (uLow), "=d" (uHigh) : "c" (MSR_PAGE_ATTRIBUTES));
	uLow = (uLow & 0xFFFF00FFu) | (PAT_WRITE_COMBINING << 8);
	__asm__ volatile ("wbinvd; wrmsr; wbinvd" : : "a" (uLow), "d" (uHigh), "c" (MSR_PAGE_ATTRIBUTES) : "memory");
	uintptr_t uTables;
	__asm__ volatile ("movq %%cr3, %0; movq %0, %%cr3" : "=r" (uTables) : : "memory"); //Forgets the pages that it remembers.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Processor::ID(uint32 uCmd, cpu_info_t *pInfo)
{
	asm volatile (
		"cpuid\n"
		: "=a" (pInfo->cpuid_eax), "=b" (pInfo->cpuid_ebx), "=c" (pInfo->cpuid_ecx), "=d" (pInfo->cpuid_edx)
		: "a" (uCmd)
	);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CPUINFO* Processor::Identify(void)
{
	cpu_info_t info;

	this->ID(0, &info);

	//Check for AMD processor.
	if((info.cpuid_ebx == AMD_CPUID_EBX)
	    && (info.cpuid_ecx == AMD_CPUID_ECX)
		&& (info.cpuid_edx == AMD_CPUID_EDX))
	{
		strcpy(this->Info.sVendor, "AMD");
	}
	//Check for Intel processor.
	else if((info.cpuid_ebx == INTEL_CPUID_EBX)
	    && (info.cpuid_ecx == INTEL_CPUID_ECX)
		&& (info.cpuid_edx == INTEL_CPUID_EDX))
	{
		strcpy(this->Info.sVendor, "Intel");
	}
	else{
		strcpy(this->Info.sVendor, "Unknown");
	}

	this->ID(1, &info);
	this->Info.uFamily = (info.cpuid_eax >> 8) & 0x0f;
	this->Info.uModel = (info.cpuid_eax >> 4) & 0x0f;
	this->Info.uStepping = (info.cpuid_eax >> 0) & 0x0f;

	return &this->Info;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The processor tells if it is virtual, and the virtual machine has a name of 12 characters: "Microsoft Hv".
bool Processor::IsHyperV(void)
{
	cpu_info_t info;

	this->ID(1, &info);
	if(!(info.cpuid_ecx & 0x80000000u))
	{
		return false;
	}
	this->ID(0x40000000u, &info);
	return info.cpuid_ebx == 0x7263694Du && info.cpuid_ecx == 0x666F736Fu && info.cpuid_edx == 0x76482074u;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
