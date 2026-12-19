////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Identifies the processor with the CPUID instruction, and enables or disables its floating point unit.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Processor.h"

#include "../../../../Common/stdlib.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MSR_PAGE_ATTRIBUTES	0x277
#define PAT_WRITE_COMBINING	0x01ul

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Processor gCPU;
Processor *CPU = (Processor *)&gCPU;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Processor::Initialize(void)
{
	if(this->Identify())
	{
		printf("        (%s, (F/M/S:%u/%u/%u)\n",
			this->Info.sVendor, this->Info.uFamily,
			this->Info.uModel, this->Info.uStepping);
	}

	this->EnableFPU();
	this->EnableWriteCombining();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Processor::DisableFPU(void)
{
	__asm__ volatile (
		"mov %%cr0,%%eax;"
		"or $8,%%eax;"
		"mov %%eax,%%cr0;"
		:
		:
		: "%eax"
	);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Processor::EnableFPU(void)
{
	__asm__ volatile (
		"mov %%cr0,%%eax;"
		"and $0xffFFffF7,%%eax;"
		"mov %%eax,%%cr0;"
		"fninit;" //Put the FPU in a known state, otherwise the first FP operation can hang.
		:
		:
		: "%eax"
	);

	//Programs may use SSE once CR4.OSFXSR says that the kernel saves its registers, see Scheduler.cpp. The other CPUs start with
	//	the same CR4.
	cpu_info_t info;
	cpuid_feature_info Features;
	Features.word = 0;
	if(this->HasID())
	{
		this->ID(1, &info);
		Features.word = info.cpuid_edx;
	}
	this->bSSE2 = Features.bits.fxsr && Features.bits.sse && Features.bits.sse2;
	if(this->bSSE2)
	{
		__asm__ volatile (
			"mov %%cr4,%%eax;"
			"or $0x200,%%eax;"
			"mov %%eax,%%cr4;"
			:
			:
			: "%eax"
		);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The page attribute table says what the cache flags of a page mean. Its entry 1, pages with only PAGE_WRITE_THROUGH, becomes
//	write combining: the CPU collects what is written and sends it in blocks of 64 bytes, instead of every 4 bytes on their own.
//	Without the table, these pages are as slow as before.
void Processor::EnableWriteCombining(void)
{
	cpu_info_t info;
	cpuid_feature_info Features;
	if(!this->HasID())
	{
		return;
	}
	this->ID(1, &info);
	Features.word = info.cpuid_edx;
	if(!Features.bits.pat)
	{
		return;
	}
	uint uLow, uHigh;
	__asm__ volatile ("rdmsr" : "=a" (uLow), "=d" (uHigh) : "c" (MSR_PAGE_ATTRIBUTES));
	uLow = (uLow & 0xFFFF00FFul) | (PAT_WRITE_COMBINING << 8);
	__asm__ volatile ("wbinvd; wrmsr; wbinvd; movl %%cr3, %%eax; movl %%eax, %%cr3" : "+a" (uLow) : "d" (uHigh), "c" (MSR_PAGE_ATTRIBUTES) : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Processor::HasSSE2(void)
{
	return this->bSSE2;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint32 Processor::HasID(void)
{
	uint32 val, ret;
	
	asm volatile (
		"pushf\n"               /* read flags */
		"popl %0\n"
		"movl %0, %1\n"
		
		"btcl $21, %1\n"        /* swap the ID bit */
		
		"pushl %1\n"            /* propagate the change into flags */
		"popf\n"
		"pushf\n"
		"popl %1\n"
		
		"andl $(1 << 21), %0\n" /* interrested only in ID bit */
		"andl $(1 << 21), %1\n"
		"xorl %1, %0\n"
		: "=r" (ret), "=r" (val)
	);
	
	return ret;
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

bool Processor::Identify(void)
{
	cpu_info_t info;

	if(this->HasID())
	{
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

		return true;
	}

	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The processor tells if it is virtual, and the virtual machine has a name of 12 characters: "Microsoft Hv".
bool Processor::IsHyperV(void)
{
	cpu_info_t info;

	if(!this->HasID())
	{
		return false;
	}
	this->ID(1, &info);
	if(!(info.cpuid_ecx & 0x80000000ul))
	{
		return false;
	}
	this->ID(0x40000000ul, &info);
	return info.cpuid_ebx == 0x7263694Dul && info.cpuid_ecx == 0x666F736Ful && info.cpuid_edx == 0x76482074ul;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
