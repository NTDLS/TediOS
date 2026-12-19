////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GDT_H_
#define _GDT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Global Descriptor Table management
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Segment selectors. The lower two bits of the user selectors are the privilege level they are used with.
#define KERNEL_CODE_SELECTOR	0x08
#define KERNEL_DATA_SELECTOR	0x10
//	The "sysret" instruction needs the three of the user in this order.
#define USER_CODE32_SELECTOR	0x1B //Also in "Start.asm".
#define USER_DATA_SELECTOR		0x23 //Also in "Start.asm".
#define USER_CODE_SELECTOR		0x2B //For 64-bit programs.
#define FIRST_TSS_SELECTOR		0x30 //Each CPU has a TSS, CPU n has FIRST_TSS_SELECTOR + (TSS_SELECTORS * n).
#define TSS_SELECTORS			0x10 //The descriptor of a TSS takes two entries, the others one.

#define MAX_CPUS				16

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" void TSS_Flush(uint uSelector); //This is in start.asm, and loads the task register.
extern "C" void GDT_Flush(); //This is in start.asm. We use this to properly reload the new segment registers.
void GDT_Set_Gate(int num, uint base, uint limit, unsigned char access, unsigned char gran);
bool GDT_Install(void);
bool GDT_InstallCpu(uint uCpu);	//Loads the TSS of another CPU, on that CPU.
void GDT_SetKernelStack(uintptr_t uStackTop); //For the CPU that calls it.

//The number of the CPU that calls it, 0 for the first one. From the task register, which is quick to read.
inline uint GDT_CpuIndex(void)
{
	ushort uSelector;
	__asm__ __volatile__ ("str %0" : "=r" (uSelector));
	const uint uIndex = (uint)(uSelector - FIRST_TSS_SELECTOR) / TSS_SELECTORS;
	return uIndex < MAX_CPUS ? uIndex : 0; //Before GDT_Install(), there is only the first CPU.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
