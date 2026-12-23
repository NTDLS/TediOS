////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_EFI_CPP_
#define _KERNEL_EFI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What is different on a PC that has started with UEFI, see Efi.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Efi.h"
#include "Paging.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LARGE_PAGE				0x200000ull
#define ENTRIES					512
#define ENTRY_TABLE				0x003		//Present and writable.
#define ENTRY_SCREEN			0x08B		//The same, 2 MB, and write combining: see PAGE_WRITE_COMBINING in Paging.cpp.
#define LEVEL4_SHIFT			39

#define RUNTIME_RESET			104			//Where the function ResetSystem is in the runtime services, in bytes.
#define RESET_COLD				0
#define RESET_POWER_OFF			2

typedef void (__attribute__((ms_abi)) *EFIRESET)(uint uType, uintptr_t uStatus, uintptr_t uBytes, void *pData);

extern "C" PAGEENTRY boot_level4[ENTRIES];	//In Start.asm: the first 4 GB at their own address.

static BOOTEFI gInfo;
static bool gUefi;
static PAGEENTRY gLevel3[ENTRIES] __attribute__((aligned(4096)));
static PAGEENTRY gLevel2[ENTRIES] __attribute__((aligned(4096)));

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The kernel uses 8 bits of each color at most. Of a screen with more, it leaves the lowest ones 0.
static void LimitColor(BOOTCOLOR *pColor)
{
	if(pColor->uBits > 8)
	{
		pColor->uPosition += pColor->uBits - 8;
		pColor->uBits = 8;
	}
}

void Efi::Initialize(const BOOTINFO *pBoot)
{
	if(!pBoot || !pBoot->uEfi)
	{
		return;
	}
	memcpy(&gInfo, PhysicalToPointer(pBoot->uEfi), sizeof(gInfo)); //The start code of the other CPUs goes there later.
	gUefi = true;
	LimitColor(&gInfo.Red);
	LimitColor(&gInfo.Green);
	LimitColor(&gInfo.Blue);
	if((ui64)gInfo.uScreenLine * gInfo.uScreenHeight > DEVICE_MAX_BYTES || !gInfo.Red.uBits || !gInfo.Green.uBits || !gInfo.Blue.uBits)
	{
		gInfo.uScreen = 0;
	}
	if(!gInfo.uScreen)
	{
		return;
	}

	//The same address that Paging_MapDevice() gives it.
	const ui64 uFirst = gInfo.uScreen & ~(LARGE_PAGE - 1);
	const ui64 uEnd = gInfo.uScreen + (ui64)gInfo.uScreenLine * gInfo.uScreenHeight;
	for(uint uPage = 0; uPage < ENTRIES && uFirst + uPage * LARGE_PAGE < uEnd; uPage++)
	{
		gLevel2[uPage] = (uFirst + uPage * LARGE_PAGE) | ENTRY_SCREEN;
	}
	gLevel3[0] = PointerToPhysical(gLevel2) | ENTRY_TABLE;
	boot_level4[DEVICE_ADDRESS >> LEVEL4_SHIFT] = PointerToPhysical(gLevel3) | ENTRY_TABLE;
}

const BOOTEFI *Efi::Info(void)
{
	return gUefi ? &gInfo : NULL;
}

byte *Efi::ScreenMemory(void)
{
	return gInfo.uScreen ? (byte *)(DEVICE_ADDRESS + gInfo.uScreen % LARGE_PAGE) : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Efi::Reset(bool bPowerOff)
{
	if(!gInfo.uRuntime || (gInfo.uRuntime >> 32))
	{
		return;
	}

	//The firmware expects all memory at its own address, which the tables of Start.asm still have. And it may use the FPU, which can belong
	//	to a process: TS would cause an exception.
	__asm__ __volatile__ ("cli; clts; movq %0, %%cr3" : : "r" (PointerToPhysical(boot_level4)) : "memory");
	const uintptr_t uReset = *(const uintptr_t *)(uintptr_t)(gInfo.uRuntime + RUNTIME_RESET);
	if(uReset && !(uReset >> 32))
	{
		((EFIRESET)uReset)(bPowerOff ? RESET_POWER_OFF : RESET_COLD, 0, 0, NULL);
	}
	__asm__ __volatile__ ("movq %0, %%cr3" : : "r" (PointerToPhysical(Paging_KernelSpace())) : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
