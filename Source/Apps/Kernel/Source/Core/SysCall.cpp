////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_SYSCALL_CPP_
#define _KERNEL_SYSCALL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Handles the system calls that processes make with the instruction "syscall".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Efi.h"
#include "Debugging.h"
#include "DriverLoader.h"
#include "SysCall.H"
#include "GDT.H"
#include "IoApic.h"
#include "IRQ.H"
#include "LineEditor.h"
#include "Loader.H"
#include "MemoryManager.h"
#include "Paging.H"
#include "Pipes.h"
#include "Power.h"
#include "Clipboard.h"
#include "Processor.h"
#include "Random.h"
#include "Scheduler.h"
#include "System.h"

#include "../Drivers/ATADisks.h"
#include "../Drivers/Clock.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/Mouse.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

#include "../FileSystems/DiskCache.h"
#include "../FileSystems/Drives.h"
#include "../FileSystems/FileManager.h"
#include "../FileSystems/SimpleFileSystem.h"

#include "../Network/Network.h"
#include "../Desktop/Desktops.h"
#include "../Desktop/RemoteScreen.h"
#include "../Sound/Mixer.h"
#include "../HyperV/SyntheticVideo.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Registers of the processor for "syscall".
#define MSR_EFER			0xC0000080u
#define MSR_STAR			0xC0000081u	//The selectors.
#define MSR_LSTAR			0xC0000082u	//The address of the kernel.
#define MAX_DEBUG_THREADS	256			//Of SYS_DEBUG_LISTTHREADS.
#define MSR_SYSCALL_MASK	0xC0000084u	//The flags that it turns off.
#define MSR_KERNEL_GS		0xC0000102u	//What SWAPGS exchanges with the address in GS.
#define EFER_SYSCALL		0x001u

#define FLAG_TRAP			0x00100u
#define FLAG_INTERRUPTS		0x00200u
#define FLAG_DIRECTION		0x00400u
#define FLAG_IO_LEVEL		0x03000u
#define FLAG_NESTED			0x04000u
#define FLAG_ALIGNMENT		0x40000u

static void WriteMsr(uint uRegister, ui64 uValue)
{
	__asm__ __volatile__ ("wrmsr" : : "c" (uRegister), "a" ((uint)uValue), "d" ((uint)(uValue >> 32)));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Tells the processor what "syscall" and "sysret" do. It starts syscall_entry with interrupts off, and without the flags that
//	a process could disturb the kernel with: single steps, the direction of copies, nested tasks and alignment checks.
bool SysCall_InstallCpu()
{
	uint uLow, uHigh;
	__asm__ __volatile__ ("rdmsr" : "=a" (uLow), "=d" (uHigh) : "c" (MSR_EFER));
	WriteMsr(MSR_EFER, ((ui64)uHigh << 32) | uLow | EFER_SYSCALL);

	//"syscall" uses the first selector for code and the one after it for the stack. "sysret" adds 16 to the second one for
	//	64-bit code, and 8 for the stack.
	WriteMsr(MSR_STAR, ((ui64)USER_CODE32_SELECTOR << 48) | ((ui64)KERNEL_CODE_SELECTOR << 32));
	WriteMsr(MSR_LSTAR, (uintptr_t)syscall_entry);
	WriteMsr(MSR_SYSCALL_MASK, FLAG_TRAP | FLAG_INTERRUPTS | FLAG_DIRECTION | FLAG_IO_LEVEL | FLAG_NESTED | FLAG_ALIGNMENT);
	WriteMsr(MSR_KERNEL_GS, (uintptr_t)GDT_SysCallStack());

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Through a copy: the memory of a process must not be used with the KLOCK of the memory manager.
static void GetMemoryInfo(SYSMEMORYINFO *pOut)
{
	MEMORYMANAGERPAGES Pages;
	SYSMEMORYINFO Info;
	memset(&Info, 0, sizeof(Info));

	Mem->GetPhysicalInfo(&Info.Physical);
	Mem->GetStatusInfo(&Info.Status);
	Mem->GetPageInfo(&Pages);

	Info.uPageCount = Pages.uCount - Pages.uHardware;
	Info.uManagerPages = Pages.uManagerPages;
	Info.uUsedPages = Pages.uUsed;
	Info.uPageSize = Pages.uSize;
	memcpy(pOut, &Info, sizeof(Info));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool GetATADisk(ushort uChannel, ushort uDisk, ATADISKINFO *pOut)
{
	ATADISKINFO *pDisk = ATA->Disk(uChannel, uDisk);
	if(!pDisk)
	{
		return false;
	}
	memcpy(pOut, pDisk, sizeof(ATADISKINFO));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ZeroATASectors(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount)
{
	ATADISKINFO *pDisk = ATA->Disk(uChannel, uDisk);
	if(!pDisk || uCount < 1 || uCount > 255
		|| uStartSector >= pDisk->uSectors || uCount > pDisk->uSectors - uStartSector)
	{
		return false;
	}

	(void)SFS->SyncDisk(uChannel, uDisk); //What the write cache has would be written over this later.
	bool bResult = ATA->ZeroSectors(uChannel, uDisk, uStartSector, uCount);
	SFS->DiskChanged(uChannel, uDisk); //This can destroy its file system.
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool GetSFSDisk(const char *sPath, SYSSFSDISKINFO *pOut)
{
	SFSENUMDISK *pDisk = SFS->GetDisk(sPath);
	if(!pDisk)
	{
		return false;
	}
	pOut->cIdentifier = pDisk->cIdentifier;
	pOut->uChannel = pDisk->uChannel;
	pOut->uDisk = pDisk->uDisk;
	pOut->uCapacity = (ui64)pDisk->uSectors * SECTOR_SIZE;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool GetConsoleInfo(uint uId, SYSCONSOLEINFO *pOut)
{
	MutexGuard Guard(&gDisplayLock);
	VCONSOLE *pConsole = Consoles::FindHosted(uId);
	if(!pConsole)
	{
		return false;
	}
	pConsole->Text.GetHostInfo(pOut);
	pOut->bGraphics = pConsole->uGraphicsWidth != 0;
	pOut->uResult = pConsole->uResult;
	pOut->iExitCode = pConsole->iExitCode;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WaitForInput(void)
{
	(void)PS2Controller::WaitForInput(true, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Never trust a pointer from a process. These terminate the process if the pointer is not valid, and then do not return.
*/
static void RequireInput(struct regs *r, uintptr_t uAddress, uintptr_t uBytes)
{
	if(!IsProcessRange(uAddress, uBytes, false))
	{
		CrashProcess("Invalid pointer passed to the kernel", r, 0);
	}
}

//For what the kernel writes. The kernel could also write to the code of a library, which every process has.
static void RequireOutput(struct regs *r, uintptr_t uAddress, uintptr_t uBytes)
{
	if(!IsProcessRange(uAddress, uBytes, true))
	{
		CrashProcess("Invalid pointer passed to the kernel", r, 0);
	}
}

//With gDisplayLock.
static bool DrawGraphics(struct regs *r, uintptr_t uAddress)
{
	GRAPHICSIMAGE Image;
	RequireInput(r, uAddress, sizeof(GRAPHICSIMAGE));
	memcpy(&Image, (const void *)uAddress, sizeof(GRAPHICSIMAGE)); //Another thread of the process could change it.

	GRAPHICSMODE Mode;
	if(!Graphics->IsValid(&Image) || !Graphics->GetCurrentMode(&Mode))
	{
		return false;
	}

	//From the first line of the image to the last line that is drawn. This can not overflow, the screen is too small.
	RequireInput(r, (uintptr_t)Image.pPixels, (Image.uY + Image.uHeight) * Mode.uWidth * sizeof(uint));
	Graphics->Draw(&Image);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Returns the length of the text, or uMaxLength if it is longer: then the rest is not checked.
static uint RequireText(struct regs *r, uintptr_t uAddress, uint uMaxLength = 0xFFFFFFFFu)
{
	uint uLength = 0;
	for(;;)
	{
		//As much of it as is in the same page. The check has to walk the page tables.
		const uint uPart = MEMORY_PAGE_SIZE - ((uAddress + uLength) % MEMORY_PAGE_SIZE);
		RequireInput(r, uAddress + uLength, uPart);
		for(const uint uEnd = uLength + uPart; uLength < uEnd; uLength++)
		{
			if(uLength == uMaxLength || !((const char *)uAddress)[uLength])
			{
				return uLength;
			}
		}
	}
}

static bool ReadDiskBlocks(struct regs *r, const char *sPath, uint uBlock, uint uCount, uintptr_t uOut)
{
	SFSENUMDISK *pDisk = SFS->GetDisk(sPath);
	if(!pDisk || uCount > SFS_MAX_READ_BLOCKS)
	{
		return false;
	}
	RequireOutput(r, uOut, uCount * pDisk->SB.uBlockSize);
	return Files->ReadBlocks(pDisk, uBlock, uCount, (void *)uOut);
}

static bool RepairDisk(struct regs *r, const char *sPath, uintptr_t uAddress)
{
	SFSREPAIR Repair;
	RequireOutput(r, uAddress, sizeof(SFSREPAIR));
	memcpy(&Repair, (const void *)uAddress, sizeof(SFSREPAIR)); //Another thread of the process could change it.

	SFSENUMDISK *pDisk = SFS->GetDisk(sPath);
	if(!pDisk)
	{
		return false;
	}
	const bool bResult = Files->Repair(pDisk, &Repair);
	memcpy((void *)uAddress, &Repair, sizeof(SFSREPAIR));
	return bResult;
}

static bool MoveDiskBlocks(struct regs *r, const char *sPath, uintptr_t uAddress)
{
	SFSMOVE Move;
	RequireOutput(r, uAddress, sizeof(SFSMOVE));
	memcpy(&Move, (const void *)uAddress, sizeof(SFSMOVE));

	SFSENUMDISK *pDisk = SFS->GetDisk(sPath);
	if(!pDisk)
	{
		return false;
	}
	const bool bResult = Files->MoveBlocks(pDisk, &Move);
	memcpy((void *)uAddress, &Move, sizeof(SFSMOVE));
	return bResult;
}

//The system calls that start a process. The texts are copied first: another thread of the process can change them or free their memory, and it
//	may only crash for that where nothing is half done, and where the thread has what is allocated.
static uint StartProcess(struct regs *r, const char *sArguments)
{
	char sPath[APPLICATION_MAX_PATH];
	RequireText(r, r->rsi);
	strncpy(sPath, (const char *)r->rsi, sizeof(sPath) - 1);
	sPath[sizeof(sPath) - 1] = '\0';

	if(r->rax == SYS_PROCESS_RUN)
	{
		RequireOutput(r, r->r10, sizeof(int));
		return RunApplication(sPath, sArguments, (int *)r->r10, r->r8);
	}
	if(r->rax == SYS_PIPE_START)
	{
		RequireOutput(r, r->r8, sizeof(uint));
		return Pipes::Start(sPath, sArguments, r->r10, (uint *)r->r8);
	}

	RequireOutput(r, r->r10, sizeof(uint));
	SYSCONSOLESTART Options;
	const bool bHosted = r->rax == SYS_CONSOLE_START;
	const bool bOptions = bHosted && r->r8;
	if(bOptions)
	{
		RequireInput(r, r->r8, sizeof(SYSCONSOLESTART));
		memcpy(&Options, (const void *)r->r8, sizeof(SYSCONSOLESTART));
	}
	return StartApplication(sPath, sArguments, (uint *)r->r10, bHosted, bOptions ? &Options : NULL);
}

//The same, with a copy of the arguments.
static uint StartProcess(struct regs *r)
{
	const uint uLength = RequireText(r, r->rdx, PROCESS_MAX_ARGUMENTS);
	if(uLength >= PROCESS_MAX_ARGUMENTS)
	{
		return PROCESS_LONG_ARGUMENTS;
	}
	THREAD *pThread = Scheduler::Current();
	char *sArguments = (char *)malloc(uLength + 1);
	if(!sArguments)
	{
		return PROCESS_NO_MEMORY;
	}
	pThread->pCallMemory = sArguments;
	memcpy(sArguments, (const void *)r->rdx, uLength);
	sArguments[uLength] = '\0';
	const uint uResult = StartProcess(r, sArguments);
	pThread->pCallMemory = NULL;
	free(sArguments);
	return uResult;
}

static uint CreateForm(struct regs *r, uintptr_t uAddress)
{
	FORMCREATE Create;
	RequireOutput(r, uAddress, sizeof(FORMCREATE));
	memcpy(&Create, (const void *)uAddress, sizeof(FORMCREATE));
	Create.sTitle[FORM_TITLE_SIZE - 1] = '\0';
	return Desktops::CreateForm(&Create);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Called by "syscall_entry" in "Start.asm". Whatever is left in r->rax is returned to the process.
*/
static uintptr_t Dispatch(struct regs *r);

//The system calls for files and disks. They have gStorageLock, see FileManager.h.
static bool IsStorageCall(uintptr_t uCall)
{
	return uCall >= SYS_ATA_GETCHANNELCOUNT && uCall <= SYS_DIR_READ;
}

//Is it a call for a file of a disk that another process has? Then ServedCall() does it, without gStorageLock: see Drives.h.
static bool IsServedCall(struct regs *r)
{
	switch(r->rax)
	{
		case SYS_FILE_CLOSE:
		case SYS_FILE_READ:
		case SYS_FILE_WRITE:
		case SYS_FILE_SEEK:
		case SYS_FILE_SETSIZE:
		case SYS_FILE_GETSIZE:
		case SYS_FILE_LOCK:
		case SYS_FILE_SYNC:
			return Drives::IsHandle(r->rsi);
		case SYS_FILE_RENAME:
			RequireText(r, r->rsi);
			RequireText(r, r->rdx);
			return Drives::Has((const char *)r->rsi) || Drives::Has((const char *)r->rdx);
		case SYS_SFS_SYNC:
			if(!r->rsi)
			{
				return false;
			}
			//Falls through.
		case SYS_SFS_GETFREE:
		case SYS_FILE_OPEN:
		case SYS_FILE_GETINFO:
		case SYS_FILE_DELETE:
		case SYS_FILE_SETTIME:
		case SYS_DIR_CREATE:
		case SYS_DIR_DELETE:
		case SYS_DIR_READ:
			RequireText(r, r->rsi);
			return Drives::Has((const char *)r->rsi);
	}
	return false;
}

static uintptr_t ServedCall(struct regs *r)
{
	const uintptr_t uP1 = r->rsi;
	const uintptr_t uP2 = r->rdx;
	const uintptr_t uP3 = r->r10;
	const char *sPath = (const char *)uP1; //IsServedCall() has checked it.
	switch(r->rax)
	{
		case SYS_FILE_OPEN:
			return Drives::OpenFile(sPath, uP2);
		case SYS_FILE_CLOSE:
			return Drives::CloseFile(uP1);
		case SYS_FILE_READ:
			RequireOutput(r, uP2, uP3);
			return Drives::ReadFile(uP1, (void *)uP2, uP3);
		case SYS_FILE_WRITE:
			RequireInput(r, uP2, uP3);
			return Drives::WriteFile(uP1, (const void *)uP2, uP3);
		case SYS_FILE_SEEK:
			return Drives::SeekFile(uP1, uP2);
		case SYS_FILE_SETSIZE:
			return Drives::SetFileSize(uP1, uP2);
		case SYS_FILE_GETSIZE:
			return Drives::GetFileSize(uP1);
		case SYS_FILE_LOCK:
			return Drives::LockFile(uP1, uP2, uP3, r->r8, r->r9);
		case SYS_FILE_SYNC:
			return Drives::SyncFile(uP1);
		case SYS_FILE_GETINFO:
			RequireOutput(r, uP2, sizeof(SYSFILEINFO));
			return Drives::GetFileInfo(sPath, (SYSFILEINFO *)uP2);
		case SYS_FILE_DELETE:
			return Drives::DeleteFile(sPath);
		case SYS_DIR_CREATE:
			return Drives::CreateDirectory(sPath);
		case SYS_DIR_DELETE:
			return Drives::DeleteDirectory(sPath);
		case SYS_FILE_RENAME:
			return Drives::Rename(sPath, (const char *)uP2);
		case SYS_FILE_SETTIME:
			RequireInput(r, uP2, sizeof(SYSFILETIME));
			return Drives::SetFileTime(sPath, (const SYSFILETIME *)uP2);
		case SYS_DIR_READ:
		{
			const uint uMaxCount = (r->r8 < 1024) ? r->r8 : 1024; //The size of the buffer must not overflow.
			RequireOutput(r, uP2, sizeof(uint));
			RequireOutput(r, uP3, uMaxCount * sizeof(SYSFILEINFO));
			return Drives::ReadDirectory(sPath, (uint *)uP2, (SYSFILEINFO *)uP3, uMaxCount);
		}
		case SYS_SFS_GETFREE:
			RequireOutput(r, uP2, sizeof(ui64));
			return Drives::GetFreeSpace(sPath, (ui64 *)uP2);
	}
	return true; //SYS_SFS_SYNC: the write cache has nothing of it.
}

//The system calls for the network. They have gNetworkLock, except those of TCP: these take the lock of a lane themselves, see Network.h.
static bool IsNetworkCall(uintptr_t uCall)
{
	return uCall >= SYS_NET_GETINFO && uCall <= SYS_NET_UDP_RECEIVE;
}

static bool TakesOwnLock(uintptr_t uCall)
{
	return uCall == SYS_NET_CONNECT || uCall == SYS_NET_LISTEN || uCall == SYS_NET_ACCEPT || uCall == SYS_NET_SEND || uCall == SYS_NET_RECEIVE
		|| uCall == SYS_NET_CLOSE || uCall == SYS_NET_GETPEER;
}

//For the log (Scroll Lock): how often each system call ran, and how long it waited for locks. Several CPUs count at once.
static volatile uint gCalls[256];
static ui64 gWaited[256];		//Microseconds.

static void CountCall(uint uCall, ui64 uWaited)
{
	(void)AtomicAdd(&gCalls[uCall & 255], 1);
	if(uWaited)
	{
		(void)__atomic_fetch_add(&gWaited[uCall & 255], uWaited, __ATOMIC_RELAXED);
	}
}

void SysCall_DumpStats(void)
{
	const struct {
		const char *sName;
		const MUTEX *pLock;
	} Locks[] = {
		{ "storage", &gStorageLock }, { "drives", &gDrivesLock }, { "network", &gNetworkLock }, { "network question", &gNetQuestionLock }, { "display", &gDisplayLock },
		{ "pipes", &gPipesLock }, { "sound", &gSoundLock }
	};
	for(uint uLock = 0; uLock < sizeof(Locks) / sizeof(Locks[0]); uLock++)
	{
		Serial->Log("Lock \"%s\": threads waited %u times for it, %llu us together.", Locks[uLock].sName, Locks[uLock].pLock->uWaits,
			Locks[uLock].pLock->uWaited);
	}
	Network::DumpStats();
	Serial->Log("System calls that waited for locks:");
	bool bShown[256] = { false };
	for(uint uRank = 0; uRank < 12; uRank++)
	{
		int iBest = -1;
		for(uint uCall = 0; uCall < 256; uCall++)
		{
			if(!bShown[uCall] && gCalls[uCall] && (iBest < 0 || gWaited[uCall] > gWaited[iBest]))
			{
				iBest = (int)uCall;
			}
		}
		if(iBest < 0 || !gWaited[iBest])
		{
			break;
		}
		bShown[iBest] = true;
		Serial->Log("  call %d (%s): %u times, waited %llu us, %llu us each.", iBest,
			IsStorageCall(iBest) ? "storage" : IsNetworkCall(iBest) ? "network" : "other", gCalls[iBest],
			gWaited[iBest], gWaited[iBest] / gCalls[iBest]);
	}
}

//SYS_DEBUG_READ and SYS_DEBUG_WRITE. Through a copy, because they have the lock of the other process.
static uint DebugMemory(struct regs *r, uint uId, uintptr_t uAddress, uintptr_t uOwn, uint uBytes, bool bWrite)
{
	if(!uBytes || uBytes > DEBUG_MAX_DATA)
	{
		return 0;
	}
	if(bWrite)
	{
		RequireInput(r, uOwn, uBytes);
	}
	else{
		RequireOutput(r, uOwn, uBytes);
	}
	void *pCopy = malloc(uBytes);
	if(!pCopy)
	{
		return 0;
	}
	uint uResult;
	if(bWrite)
	{
		memcpy(pCopy, (const void *)uOwn, uBytes);
		uResult = Debugging::Write(uId, uAddress, pCopy, uBytes);
	}
	else{
		uResult = Debugging::Read(uId, uAddress, pCopy, uBytes);
		memcpy((void *)uOwn, pCopy, uResult);
	}
	free(pCopy);
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" void SysCall_Handler(struct regs *r)
{
	//No system call has the kernel lock: each takes the locks of what it uses, see Locks.h. The first ones here only read a value.
	Scheduler::Current()->bInterrupted = false; //CTRL+C from here on also ends a wait that starts after it. What came before is in KillCommand().
	switch(r->rax)
	{
		case SYS_KBD_GETBREAK:
			r->rax = KBD->KillCommand();
			break;
		case SYS_TIME_GETTICKS:
			r->rax = GetTickCount();
			break;
		case SYS_PROCESS_GETID:
			r->rax = CurrentProcessId();
			break;
		case SYS_THREAD_GETID:
			r->rax = Scheduler::Current()->uId;
			break;
		case SYS_THREAD_SETBASE:
			r->rax = Scheduler::SetThreadBase(r->rsi);
			break;
		case SYS_THREAD_CPUCOUNT:
			r->rax = Scheduler::CpuCount();
			break;
		case SYS_THREAD_YIELD:
			Scheduler::Yield(); //ReturnToProcess() below switches.
			r->rax = 0;
			break;
		case SYS_SFS_GETERROR:
			r->rax = Files->LastError(); //Of this thread.
			break;
		default:
		{
			const uint uCall = (uint)r->rax;
			const ui64 uBefore = Scheduler::Current()->uMutexWaited;
			r->rax = Dispatch(r);
			CountCall(uCall, Scheduler::Current()->uMutexWaited - uBefore);
			break;
		}
	}

	//A thread that was woken meanwhile can run now, on the way back to the process.
	Scheduler::ReturnToProcess();
	EndIfKilled();
	Debugging::BeforeReturn();
	Bkl::AssertFree("a system call");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The system calls that can need a lock. This takes the ones of files, disks and the network, for the others the functions that it calls do.
static uintptr_t Dispatch(struct regs *r)
{
	const uintptr_t uP1 = r->rsi;
	const uintptr_t uP2 = r->rdx;
	const uintptr_t uP3 = r->r10;
	const uintptr_t uP4 = r->r8;
	const uintptr_t uP5 = r->r9;

	THREAD *pThread = Scheduler::Current();
	pThread->uSysCall = r->rax;
	uintptr_t uResult = 0;

	//The disk drivers wait in the middle of their work. A process that crashes in the call gives the lock back.
	//A call for a file or the network can use the pixels of a form of its process, to read a picture to it. While one runs in another thread,
	//	these must not go away, so the two calls that free pixels wait for it.
	bool bStorage = IsStorageCall(r->rax);
	if(bStorage && IsServedCall(r))
	{
		uResult = ServedCall(r);
		pThread->uSysCall = NO_SYSCALL;
		return uResult;
	}
	const bool bNetwork = IsNetworkCall(r->rax) && !TakesOwnLock(r->rax);
	bool bAllNetwork = false;
	const bool bQuestion = (r->rax == SYS_NET_CONFIGURE || r->rax == SYS_NET_PING || r->rax == SYS_NET_RESOLVE);
	if(bStorage)
	{
		Scheduler::Lock(&gStorageLock);
	}
	else if(bNetwork)
	{
		if(bQuestion)
		{
			Scheduler::Lock(&gNetQuestionLock); //First: a call that waits for its answer has this one, and not the other.
		}
		Scheduler::Lock(&gNetworkLock);
	}
	else if((r->rax == SYS_FORM_DESTROY || r->rax == SYS_FORM_SETBOUNDS) && CurrentProcess()->uLiveThreads > 1)
	{
		Scheduler::Lock(&gStorageLock);
		Network::LockAll();
		bStorage = true;
		bAllNetwork = true;
	}

	switch(r->rax)
	{
		//Memory:
		case SYS_MEM_GROWHEAP:
			uResult = GrowProcessHeap(uP1);
			break;
		case SYS_MEM_GETINFO:
			RequireOutput(r, uP1, sizeof(SYSMEMORYINFO));
			GetMemoryInfo((SYSMEMORYINFO *)uP1);
			break;

		//Screen:
		case SYS_SCREEN_PUTCH:
			if(Pipes::Current())
			{
				const char cText = (char)uP1;
				Pipes::Write(Pipes::Current(), &cText, 1);
				break;
			}
			Console->PutCh((uchar)uP1, uP2 != 0);
			break;
		case SYS_SCREEN_PUTS:
			RequireText(r, uP1);
			if(Pipes::Current())
			{
				Pipes::Write(Pipes::Current(), (const char *)uP1, strlen((const char *)uP1));
				break;
			}
			Console->PutS((const char *)uP1);
			break;
		case SYS_SCREEN_GOTOXY:
			Console->GotoXY(uP1, uP2);
			break;
		case SYS_SCREEN_SETATTRIB:
			Console->SetAttributes(uP1);
			break;
		case SYS_SCREEN_CLS:
			Console->Clear();
			break;
		case SYS_SCREEN_SHOWCURSOR:
			if(uP1)
			{
				Console->ShowCursor();
			}
			else{
				Console->HideCursor();
			}
			break;
		case SYS_SCREEN_GETINFO:
			RequireOutput(r, uP1, sizeof(SYSSCREENINFO));
			Console->GetInfo((SYSSCREENINFO *)uP1);
			if(Pipes::Current())
			{
				((SYSSCREENINFO *)uP1)->uX = Pipes::IsLineStart(Pipes::Current()) ? 0 : 1; //It has no screen, but there are lines.
			}
			break;
		case SYS_SCREEN_READ:
			RequireOutput(r, uP1, uP2);
			uResult = Console->ReadPage((void *)uP1, uP2);
			break;
		case SYS_SCREEN_WRITE:
			RequireInput(r, uP1, uP2);
			uResult = Console->WritePage((const void *)uP1, uP2);
			break;

		//Graphics:
		case SYS_GRAPHICS_GETMODE:
			RequireOutput(r, uP2, sizeof(GRAPHICSMODE));
			SyntheticVideo::WaitUntilReady();
		{
			MutexGuard Guard(&gDisplayLock);
			uResult = Graphics->GetMode(uP1, (GRAPHICSMODE *)uP2);
			break;
		}
		case SYS_GRAPHICS_START:
			SyntheticVideo::WaitUntilReady();
			uResult = Consoles::StartGraphics(uP1, uP2);
			break;
		case SYS_GRAPHICS_STOP:
		{
			MutexGuard Guard(&gDisplayLock);
			Graphics->Stop();
			break;
		}
		case SYS_GRAPHICS_DRAW:
			if(Consoles::LockFront())
			{
				uResult = DrawGraphics(r, uP1);
				Scheduler::Unlock(&gDisplayLock);
			}
			break;
		case SYS_GRAPHICS_GETFONT:
		{
			RequireOutput(r, uP1, GRAPHICS_FONT_BYTES);
			MutexGuard Guard(&gDisplayLock);
			uResult = Graphics->GetFont((void *)uP1);
			break;
		}

		//Desktops and forms:
		case SYS_DESKTOP_CREATE:
			SyntheticVideo::WaitUntilReady();
			uResult = Desktops::Create(uP1, uP2, uP3);
			break;
		case SYS_DESKTOP_SETSIZE:
			SyntheticVideo::WaitUntilReady();
			uResult = Desktops::SetSize(uP1, uP2);
			break;
		case SYS_DESKTOP_PREFERENCES:
			uResult = Desktops::PreferencesChanged();
			break;
		case SYS_REMOTE_START:
			SyntheticVideo::WaitUntilReady();
			uResult = RemoteScreen::Start();
			break;
		case SYS_REMOTE_STOP:
			RemoteScreen::Stop();
			break;
		case SYS_REMOTE_READ:
			RequireOutput(r, uP1, sizeof(SYSSCREENSTATE));
			RequireOutput(r, uP5, SCREEN_TEXT_BYTES);
			if(uP3 > SCREEN_MAX_SIZE || uP4 > SCREEN_MAX_SIZE)
			{
				break;
			}
			if(uP3 && uP4)
			{
				RequireOutput(r, uP2, uP3 * uP4 * sizeof(uint));
			}
			uResult = RemoteScreen::Read((SYSSCREENSTATE *)uP1, (uint *)uP2, uP3, uP4, (ushort *)uP5);
			break;
		case SYS_REMOTE_SETSIZE:
			uResult = RemoteScreen::SetSize(uP1, uP2);
			break;
		case SYS_REMOTE_INPUT:
		{
			RequireInput(r, uP1, sizeof(SCREENINPUT));
			const SCREENINPUT Input = *(const SCREENINPUT *)uP1; //Another thread can change it meanwhile.
			uResult = RemoteScreen::Input(&Input, uP2 != 0);
			break;
		}
		case SYS_DESKTOP_GETINFO:
			RequireOutput(r, uP1, sizeof(SYSDESKTOPINFO));
			uResult = Desktops::GetInfo((SYSDESKTOPINFO *)uP1);
			break;
		case SYS_DESKTOP_JOIN:
			uResult = Desktops::Join(uP1 != 0);
			break;
		case SYS_DESKTOP_SETWORKAREA:
			uResult = Desktops::SetWorkArea((int)uP1, (int)uP2, uP3, uP4);
			break;
		case SYS_DESKTOP_LIST:
			if(uP2 > 0xFFFFFFFFu / sizeof(SYSFORMINFO))
			{
				CrashProcess("Invalid pointer passed to the kernel", r, 0);
			}
			RequireOutput(r, uP1, uP2 * sizeof(SYSFORMINFO));
			uResult = Desktops::List((SYSFORMINFO *)uP1, uP2);
			break;
		case SYS_FORM_CREATE:
			uResult = CreateForm(r, uP1);
			break;
		case SYS_FORM_DESTROY:
			uResult = Desktops::DestroyForm(uP1);
			break;
		case SYS_FORM_SETBOUNDS:
			uResult = Desktops::SetBounds(uP1, (int)uP2, (int)uP3, uP4, uP5);
			break;
		case SYS_FORM_SETSTATE:
			uResult = Desktops::SetState(uP1, uP2);
			break;
		case SYS_FORM_SETTITLE:
			RequireText(r, uP2);
			uResult = Desktops::SetTitle(uP1, (const char *)uP2);
			break;
		case SYS_FORM_ACTIVATE:
			uResult = Desktops::Activate(uP1);
			break;
		case SYS_FORM_GETPIXELS:
			uResult = Desktops::GetPixels(uP1);
			break;
		case SYS_FORM_DRAW:
			uResult = Desktops::Draw(uP1, uP2, uP3, uP4, uP5);
			break;
		case SYS_FORM_WAITEVENT:
			RequireOutput(r, uP1, sizeof(FORMEVENT));
			uResult = Desktops::WaitEvent((FORMEVENT *)uP1, uP2);
			break;

		case SYS_DRAG_START:
			RequireInput(r, uP2, uP3);
			uResult = Desktops::StartDrag(uP1, (const void *)uP2, uP3, uP4);
			break;
		case SYS_DRAG_GET:
			if(uP3)
			{
				RequireOutput(r, uP2, uP3);
			}
			uResult = Desktops::GetDrag(uP1, (void *)uP2, uP3);
			break;

		//Keyboard:
		case SYS_KBD_GETTEXT:
			RequireOutput(r, uP1, uP2);
			RequireOutput(r, uP3, sizeof(LINEINPUT));
			uResult = Editor->GetText((char *)uP1, uP2, (LINEINPUT *)uP3);
			break;
		case SYS_KBD_GETKEY:
			RequireOutput(r, uP1, sizeof(KEYPRESS));
			uResult = KBD->GetLastKey((KEYPRESS *)uP1);
			if(!uResult && uP2)
			{
				uResult = KBD->GetNextKey((KEYPRESS *)uP1);
			}
			break;
		case SYS_KBD_GETBREAK:
			uResult = KBD->KillCommand();
			break;
		case SYS_KBD_SETBREAK:
			uResult = KBD->KillCommand(uP1 != 0);
			break;
		case SYS_KBD_BREAKASKEY:
			uResult = CurrentProcess()->bBreakAsKey;
			CurrentProcess()->bBreakAsKey = uP1 != 0;
			break;
		case SYS_KBD_GETSTATE:
			RequireOutput(r, uP1, sizeof(KEYSTATE));
			uResult = KBD->GetState((KEYSTATE *)uP1);
			break;

		//Mouse:
		case SYS_MOUSE_SHOWPOINTER:
			uResult = Mouse->IsPresent() && Consoles::LockFront();
			if(uResult)
			{
				Graphics->ShowPointer(uP1 != 0);
				Scheduler::Unlock(&gDisplayLock);
			}
			break;
		case SYS_MOUSE_GETEVENT:
			RequireOutput(r, uP1, sizeof(MOUSEEVENT));
			uResult = Mouse->GetEvent((MOUSEEVENT *)uP1);
			break;
		case SYS_MOUSE_CAPTURE:
		{
			MutexGuard Guard(&gDisplayLock);
			uResult = Mouse->Capture(uP1 != 0);
			break;
		}
		case SYS_MOUSE_GETMOTION:
			RequireOutput(r, uP1, sizeof(MOUSEMOTION));
			uResult = Mouse->GetMotion((MOUSEMOTION *)uP1);
			break;

		case SYS_INPUT_WAIT:
			WaitForInput();
			break;

		//Serial ports:
		case SYS_SERIAL_OPEN:
			uResult = uP1 < SERIAL_PORTS && SerialPorts[uP1].Open();
			break;
		case SYS_SERIAL_CLOSE:
			if(uP1 < SERIAL_PORTS && SerialPorts[uP1].IsOpenBy(CurrentProcessId()))
			{
				SerialPorts[uP1].Close();
			}
			break;
		case SYS_SERIAL_READ:
			RequireOutput(r, uP2, uP3);
			uResult = (uP1 < SERIAL_PORTS && SerialPorts[uP1].IsOpenBy(CurrentProcessId()))
				? SerialPorts[uP1].Read((void *)uP2, uP3) : 0;
			break;
		case SYS_SERIAL_WRITE:
			RequireInput(r, uP2, uP3);
			uResult = uP1 < SERIAL_PORTS && SerialPorts[uP1].IsOpenBy(CurrentProcessId())
				&& SerialPorts[uP1].Write((const void *)uP2, uP3);
			break;
		case SYS_SERIAL_WAIT:
			SerialPort::WaitForData(uP1);
			break;

		//Time:
		case SYS_TIME_GETTIME:
			RequireOutput(r, uP1, sizeof(SystemTime));
			GetTime((SystemTime *)uP1);
			break;
		case SYS_TIME_GETDATE:
			RequireOutput(r, uP1, sizeof(SystemDate));
			GetDate((SystemDate *)uP1);
			break;
		case SYS_TIME_GETTICKS:
			uResult = GetTickCount();
			break;

		case SYS_TIME_SLEEP:
			uResult = (!KBD->KillCommand() && Scheduler::Sleep(uP1, true)) ? 1 : 0;
			break;

		//Physical disks:
		case SYS_ATA_GETCHANNELCOUNT:
			uResult = ATA->ChannelCount();
			break;
		case SYS_ATA_GETCHANNEL:
			RequireOutput(r, uP2, sizeof(SYSCHANNELINFO));
			uResult = ATA->GetChannelInfo(uP1, (SYSCHANNELINFO *)uP2);
			break;
		case SYS_ATA_GETDISK:
			RequireOutput(r, uP3, sizeof(ATADISKINFO));
			uResult = GetATADisk(uP1, uP2, (ATADISKINFO *)uP3);
			break;
		case SYS_ATA_ZEROSECTORS:
			uResult = ZeroATASectors(uP1, uP2, uP3, uP4);
			break;
		case SYS_ATA_DEBUG:
			ATA->Debug();
			break;

		//File system:
		case SYS_SFS_GETDISK:
			RequireText(r, uP1);
			RequireOutput(r, uP2, sizeof(SYSSFSDISKINFO));
			uResult = GetSFSDisk((const char *)uP1, (SYSSFSDISKINFO *)uP2);
			break;
		case SYS_SFS_FORMATSTEP:
			RequireOutput(r, uP4, sizeof(uint));
			uResult = SFS->FormatStep(uP1, uP2, uP3, (uint *)uP4);
			break;
		case SYS_SFS_LISTDISKS:
			RequireOutput(r, uP1, ((uP2 > 32) ? 32 : uP2) * sizeof(SYSDISKINFO));
			uResult = Files->ListDisks((SYSDISKINFO *)uP1, (uP2 > 32) ? 32 : uP2);
			break;
		case SYS_SFS_GETFREE:
			RequireText(r, uP1);
			RequireOutput(r, uP2, sizeof(ui64));
			uResult = Files->GetFreeSpace((const char *)uP1, (ui64 *)uP2);
			break;
		case SYS_SFS_WRITEBOOT:
			RequireText(r, uP1);
			if(uP3)
			{
				RequireInput(r, uP2, uP3);
			}
			uResult = Files->WriteBootCode((const char *)uP1, (const byte *)uP2, uP3, uP4 != 0);
			break;

		case SYS_SFS_READBLOCKS:
			RequireText(r, uP1);
			uResult = ReadDiskBlocks(r, (const char *)uP1, uP2, uP3, uP4);
			break;
		case SYS_SFS_GETCHANGES:
		{
			RequireText(r, uP1);
			const SFSENUMDISK *pDisk = SFS->GetDisk((const char *)uP1);
			uResult = pDisk ? pDisk->uChanges : 0;
			break;
		}
		case SYS_SFS_REPAIR:
			RequireText(r, uP1);
			uResult = RepairDisk(r, (const char *)uP1, uP2);
			break;
		case SYS_SFS_MOVE:
			RequireText(r, uP1);
			uResult = MoveDiskBlocks(r, (const char *)uP1, uP2);
			break;
		case SYS_SFS_SYNC:
			if(uP1)
			{
				RequireText(r, uP1);
			}
			uResult = Files->Sync((const char *)uP1);
			break;
		case SYS_SFS_GETCACHE:
			RequireOutput(r, uP1, sizeof(SYSIOCACHEINFO));
			IOCache->GetInfo((SYSIOCACHEINFO *)uP1);
			break;
		case SYS_SFS_SETCACHE:
		{
			RequireInput(r, uP1, sizeof(SYSIOCACHESETTINGS));
			const SYSIOCACHESETTINGS Settings = *(const SYSIOCACHESETTINGS *)uP1; //The process can change it meanwhile.
			uResult = Files->SetCache(&Settings);
			break;
		}
		case SYS_SFS_RECOVER:
			uResult = Files->Recover(uP1, uP2, uP3 != 0);
			break;

		//Files and directories:
		case SYS_FILE_OPEN:
			RequireText(r, uP1);
			uResult = Files->OpenFile((const char *)uP1, uP2);
			break;
		case SYS_FILE_CLOSE:
			uResult = Files->CloseFile(uP1);
			break;
		case SYS_FILE_READ:
			RequireOutput(r, uP2, uP3);
			uResult = Files->ReadFile(uP1, (void *)uP2, uP3);
			break;
		case SYS_FILE_WRITE:
			RequireInput(r, uP2, uP3);
			uResult = Files->WriteFile(uP1, (const void *)uP2, uP3);
			break;
		case SYS_FILE_SEEK:
			uResult = Files->SeekFile(uP1, uP2);
			break;
		case SYS_FILE_SETSIZE:
			uResult = Files->SetFileSize(uP1, uP2);
			break;
		case SYS_FILE_GETSIZE:
			uResult = Files->GetFileSize(uP1);
			break;
		case SYS_FILE_LOCK:
			uResult = Files->LockFile(uP1, uP2, uP3, uP4, uP5);
			break;
		case SYS_FILE_SYNC:
			uResult = Files->SyncFile(uP1);
			break;
		case SYS_FILE_WAITUNLOCK:
			uResult = Files->WaitUnlock(uP1);
			break;
		case SYS_FILE_GETINFO:
			RequireText(r, uP1);
			RequireOutput(r, uP2, sizeof(SYSFILEINFO));
			uResult = Files->GetFileInfo((const char *)uP1, (SYSFILEINFO *)uP2);
			break;
		case SYS_FILE_DELETE:
			RequireText(r, uP1);
			uResult = Files->DeleteFile((const char *)uP1);
			break;
		case SYS_DIR_CREATE:
			RequireText(r, uP1);
			uResult = Files->CreateDirectory((const char *)uP1);
			break;
		case SYS_DIR_DELETE:
			RequireText(r, uP1);
			uResult = Files->DeleteDirectory((const char *)uP1);
			break;
		case SYS_FILE_RENAME:
			RequireText(r, uP1);
			RequireText(r, uP2);
			uResult = Files->Rename((const char *)uP1, (const char *)uP2);
			break;
		case SYS_FILE_SETTIME:
			RequireText(r, uP1);
			RequireInput(r, uP2, sizeof(SYSFILETIME));
			uResult = Files->SetFileTime((const char *)uP1, (const SYSFILETIME *)uP2);
			break;
		case SYS_DIR_READ:
		{
			const uint uMaxCount = (uP4 < 1024) ? uP4 : 1024; //The size of the buffer must not overflow.
			RequireText(r, uP1);
			RequireOutput(r, uP2, sizeof(uint));
			RequireOutput(r, uP3, uMaxCount * sizeof(SYSFILEINFO));
			uResult = Files->ReadDirectory((const char *)uP1, (uint *)uP2, (SYSFILEINFO *)uP3, uMaxCount);
			break;
		}

		//Processes:
		case SYS_PROCESS_RUN:
		case SYS_PROCESS_START:
		case SYS_CONSOLE_START:
		case SYS_PIPE_START:
			uResult = StartProcess(r);
			break;
		case SYS_PROCESS_GETARGUMENTS:
			RequireOutput(r, uP1, uP2);
			uResult = GetProcessArguments((char *)uP1, uP2);
			break;
		case SYS_ENV_GET:
			RequireText(r, uP1);
			if(uP3) //Otherwise only the length is asked for.
			{
				RequireOutput(r, uP2, uP3);
			}
			uResult = GetProcessEnv((const char *)uP1, (char *)uP2, uP3);
			break;
		case SYS_ENV_SET:
			RequireText(r, uP1);
			RequireText(r, uP2);
			uResult = SetProcessEnv((const char *)uP1, (const char *)uP2);
			break;
		case SYS_ENV_ENUM:
			if(uP3)
			{
				RequireOutput(r, uP2, uP3);
			}
			uResult = EnumProcessEnv(uP1, (char *)uP2, uP3);
			break;
		//Network:
		case SYS_NET_GETINFO:
			RequireOutput(r, uP1, sizeof(SYSNETINFO));
			uResult = Network::GetInfo((SYSNETINFO *)uP1);
			break;
		case SYS_NET_CONFIGURE:
		{
			RequireInput(r, uP1, sizeof(SYSNETINFO));
			uResult = Network::Configure((const SYSNETINFO *)uP1);
			break;
		}
		case SYS_NET_PING:
			uResult = Network::Ping(uP1, uP2, uP3);
			break;
		case SYS_NET_RESOLVE:
		{
			RequireText(r, uP1);
			RequireOutput(r, uP2, sizeof(uint));
			//Copies, because the memory of the process can be gone after the wait: the pixels of a form.
			char sName[256];
			uint uAddress = 0;
			strncpy(sName, (const char *)uP1, sizeof(sName) - 1);
			sName[sizeof(sName) - 1] = '\0'; //Too long for a name then, and refused.
			uResult = Network::Resolve(sName, &uAddress);
			if(uResult)
			{
				RequireOutput(r, uP2, sizeof(uint));
				*(uint *)uP2 = uAddress;
			}
			break;
		}
		case SYS_NET_CONNECT:
			uResult = Network::Connect(uP1, uP2, uP3, CurrentProcessId());
			break;
		case SYS_NET_LISTEN:
			uResult = Network::Listen(uP1, CurrentProcessId());
			break;
		case SYS_NET_ACCEPT:
			uResult = Network::Accept(uP1, uP2, CurrentProcessId());
			break;
		case SYS_NET_SEND:
			RequireInput(r, uP2, uP3);
			uResult = Network::Send(uP1, (const void *)uP2, uP3, CurrentProcessId());
			break;
		case SYS_NET_RECEIVE:
			RequireOutput(r, uP2, uP3);
			uResult = Network::Receive(uP1, (void *)uP2, uP3, uP4, CurrentProcessId());
			break;
		case SYS_NET_CLOSE:
			uResult = Network::Close(uP1, CurrentProcessId());
			break;
		case SYS_NET_GETPEER:
			RequireOutput(r, uP2, sizeof(SYSNETPEER));
			uResult = Network::GetPeer(uP1, (SYSNETPEER *)uP2, CurrentProcessId());
			break;
		case SYS_NET_UDP_OPEN:
			uResult = Network::UdpOpen(uP1, CurrentProcessId());
			break;
		case SYS_NET_UDP_SEND:
			RequireInput(r, uP4, uP5);
			uResult = Network::UdpSend(uP1, uP2, uP3, (const void *)uP4, uP5, CurrentProcessId());
			break;
		case SYS_NET_UDP_RECEIVE:
			RequireOutput(r, uP2, uP3);
			if(uP5)
			{
				RequireOutput(r, uP5, sizeof(SYSNETPEER));
			}
			uResult = Network::UdpReceive(uP1, (void *)uP2, uP3, uP4, (SYSNETPEER *)uP5, CurrentProcessId());
			break;

		case SYS_PROCESS_GETPATH:
			RequireOutput(r, uP1, uP2);
			GetProcessPath((char *)uP1, uP2);
			break;
		case SYS_PROCESS_GETDIRECTORY:
			RequireOutput(r, uP1, uP2);
			GetProcessDirectory((char *)uP1, uP2);
			break;
		case SYS_PROCESS_SETDIRECTORY:
			RequireText(r, uP1);
			uResult = SetProcessDirectory((const char *)uP1);
			break;
		case SYS_PIPE_READ:
			RequireOutput(r, uP2, uP3);
			uResult = Pipes::Read(uP1, (void *)uP2, uP3, uP4);
			break;
		case SYS_PIPE_CLOSE:
			RequireOutput(r, uP2, sizeof(int));
			uResult = Pipes::Close(uP1, (int *)uP2);
			break;
		case SYS_PIPE_GETINPUT:
			RequireOutput(r, uP1, uP2);
			uResult = Pipes::GetInput((void *)uP1, uP2);
			break;
		case SYS_CLIPBOARD_SET:
			if(uP2)
			{
				RequireInput(r, uP1, uP2);
			}
			uResult = Clipboard::Set((const void *)uP1, uP2, uP3);
			break;
		case SYS_CLIPBOARD_GET:
			if(uP2)
			{
				RequireOutput(r, uP1, uP2);
			}
			uResult = Clipboard::Get((void *)uP1, uP2, uP3);
			break;
		case SYS_SOUND_OPEN:
			uResult = Mixer::Open(uP1);
			break;
		case SYS_SOUND_WRITE:
		{
			const uint uFrames = (uP3 > SOUND_MAX_BUFFER) ? SOUND_MAX_BUFFER : uP3;
			RequireInput(r, uP2, uFrames * SOUND_FRAME_BYTES);
			uResult = Mixer::Write(uP1, (const short *)uP2, uFrames);
			break;
		}
		case SYS_SOUND_PENDING:
			uResult = Mixer::Pending(uP1);
			break;
		case SYS_SOUND_CONTROL:
			uResult = Mixer::Control(uP1, uP2, uP3);
			break;
		case SYS_SOUND_CLOSE:
			uResult = Mixer::Close(uP1, uP2 != 0);
			break;
		case SYS_SOUND_SETVOLUME:
			uResult = Mixer::SetVolume(uP1, uP2 != 0);
			break;
		case SYS_SOUND_GETSTATE:
			RequireOutput(r, uP1, sizeof(SYSSOUNDSTATE));
			Mixer::GetState((SYSSOUNDSTATE *)uP1);
			break;
		case SYS_SOUND_LISTEN:
			uResult = Mixer::Listen(uP1);
			break;
		case SYS_SOUND_READ:
		{
			const uint uFrames = (uP2 > SOUND_MAX_BUFFER) ? SOUND_MAX_BUFFER : uP2;
			RequireOutput(r, uP1, uFrames * SOUND_FRAME_BYTES);
			uResult = Mixer::Read((short *)uP1, uFrames);
			break;
		}
		case SYS_DRIVE_CREATE:
		{
			RequireOutput(r, uP1, sizeof(SYSDISKINFO));
			MutexGuard Guard(&gStorageLock); //For the letters of the other disks.
			uResult = Drives::Create((SYSDISKINFO *)uP1, uP2 != 0);
			break;
		}
		case SYS_DRIVE_REMOVE:
			uResult = Drives::Remove(uP1);
			break;
		case SYS_DRIVE_SETSPACE:
			uResult = Drives::SetSpace(uP1, uP2, uP3);
			break;
		case SYS_DRIVE_NEXT:
			RequireOutput(r, uP2, sizeof(DRIVEREQUEST));
			RequireOutput(r, uP3, DRIVE_MAX_DATA);
			uResult = Drives::Next(uP1, (DRIVEREQUEST *)uP2, (void *)uP3, uP4);
			break;
		case SYS_DRIVE_ANSWER:
		{
			RequireInput(r, uP2, sizeof(DRIVEANSWER));
			const DRIVEANSWER Answer = *(const DRIVEANSWER *)uP2; //The process can change it meanwhile.
			if(uP3 && Answer.uBytes <= DRIVE_MAX_DATA)
			{
				RequireInput(r, uP3, Answer.uBytes);
			}
			uResult = Drives::Answer(uP1, &Answer, (Answer.uBytes <= DRIVE_MAX_DATA) ? (const void *)uP3 : NULL);
			break;
		}
		case SYS_CLIPBOARD_GETCHANGES:
			uResult = Clipboard::Changes();
			break;
		case SYS_PIPE_GETSTATE:
			uResult = Pipes::GetState();
			break;
		case SYS_INPUT_CREATE:
			uResult = Pipes::CreateInput(uP1);
			break;
		case SYS_INPUT_WRITE:
			RequireInput(r, uP2, uP3);
			uResult = Pipes::WriteInput(uP1, (const void *)uP2, uP3);
			break;
		case SYS_INPUT_END:
			Pipes::EndInput(uP1);
			break;

		//Libraries:
		case SYS_DRIVER_LIST:
		{
			const uint uMaxCount = (uP2 > 1024) ? 1024 : uP2;
			if(uMaxCount > 0)
			{
				RequireOutput(r, uP1, uMaxCount * sizeof(DRIVERLISTITEM));
			}
			uResult = DriverLoader::List((DRIVERLISTITEM *)uP1, uMaxCount);
			break;
		}
		case SYS_LIBRARY_LIST:
		{
			const uint uMaxCount = (uP2 > 1024) ? 1024 : uP2; //So that the size can not overflow.
			if(uMaxCount > 0)
			{
				RequireOutput(r, uP1, uMaxCount * sizeof(LIBRARYINFO));
			}
			MutexGuard Guard(&gStorageLock);
			uResult = Libraries::List((LIBRARYINFO *)uP1, uMaxCount);
			break;
		}
		case SYS_LIBRARY_GETFAILED:
			RequireOutput(r, uP1, uP2);
			GetFailedLibrary((char *)uP1, uP2);
			break;
		case SYS_SYSTEM_ISUEFI:
			uResult = Efi::Info() != NULL;
			break;

		case SYS_SYSTEM_GETBOOTDISK:
			uResult = (uintptr_t)(byte)SFS->BootDisk();
			break;
		case SYS_CONSOLE_GETINFO:
			RequireOutput(r, uP2, sizeof(SYSCONSOLEINFO));
			uResult = GetConsoleInfo(uP1, (SYSCONSOLEINFO *)uP2);
			break;
		case SYS_CONSOLE_READ:
		{
			MutexGuard Guard(&gDisplayLock);
			VCONSOLE *pConsole = Consoles::FindHosted(uP1);
			SYSSCREENINFO Info;
			if(pConsole && uP3 <= CONSOLE_HISTORY_LINES + TEXT_MAX_CELLS) //The size can not overflow.
			{
				pConsole->Text.GetInfo(&Info);
				RequireOutput(r, uP4, uP3 * Info.uWidth * sizeof(ushort));
				uResult = pConsole->Text.ReadLines(uP2, uP3, (ushort *)uP4);
			}
			break;
		}
		case SYS_CONSOLE_SENDKEY:
		{
			RequireInput(r, uP2, sizeof(KEYPRESS));
			const KEYPRESS Key = *(const KEYPRESS *)uP2; //SendKey() has a KLOCK.
			MutexGuard Guard(&gDisplayLock);
			VCONSOLE *pConsole = Consoles::FindHosted(uP1);
			uResult = pConsole && Consoles::SendKey(pConsole, &Key);
			break;
		}
		case SYS_CONSOLE_BREAK:
		{
			MutexGuard Guard(&gDisplayLock);
			VCONSOLE *pConsole = Consoles::FindHosted(uP1);
			if(pConsole)
			{
				Consoles::BreakHosted(pConsole);
			}
			uResult = (pConsole != NULL);
			break;
		}
		case SYS_CONSOLE_WAIT:
			uResult = Consoles::WaitForChange(uP1, uP2);
			break;
		case SYS_PROCESS_WAIT:
			RequireOutput(r, uP3, sizeof(int));
			uResult = WaitProcess(uP1, uP2, (int *)uP3);
			break;
		case SYS_PROCESS_KILL:
			uResult = KillProcess(uP1);
			break;
		case SYS_PROCESS_SHOW:
			uResult = ShowProcess(uP1);
			break;
		case SYS_PROCESS_LIST:
		{
			const uint uMaxCount = (uP2 > 1024) ? 1024 : uP2; //So that the size can not overflow.
			if(uMaxCount > 0)
			{
				RequireOutput(r, uP1, uMaxCount * sizeof(PROCESSINFO));
			}
			//Through a copy, because the list has a KLOCK.
			PROCESSINFO *pList = uMaxCount ? (PROCESSINFO *)malloc(uMaxCount * sizeof(PROCESSINFO)) : NULL;
			uResult = ListProcesses(pList, pList ? uMaxCount : 0);
			if(pList)
			{
				memcpy((void *)uP1, pList, ((uResult < uMaxCount) ? uResult : uMaxCount) * sizeof(PROCESSINFO));
				free(pList);
			}
			break;
		}
		case SYS_RANDOM_GET:
			RequireOutput(r, uP1, uP2);
			Random::Get((void *)uP1, uP2);
			break;
		case SYS_CPU_GETFEATURES:
			uResult = CPUFEATURE_SSE2; //Every 64-bit processor has it.
			break;
		case SYS_CPU_GETINFO:
		{
			uResult = Scheduler::CpuCount();
			const uint uFilled = (uP2 < uResult) ? uP2 : uResult;
			if(uFilled > 0)
			{
				RequireOutput(r, uP1, uFilled * sizeof(SYSCPUINFO));
			}
			for(uint uCpu = 0; uCpu < uFilled; uCpu++)
			{
				((SYSCPUINFO *)uP1)[uCpu].uTime = GetTickCount();
				((SYSCPUINFO *)uP1)[uCpu].uIdleTime = Scheduler::IdleTime(uCpu);
			}
			break;
		}
		case SYS_INTERRUPT_GETINFO:
			RequireOutput(r, uP2, sizeof(SYSINTERRUPTINFO));
			uResult = IRQ_GetInfo(uP1, (SYSINTERRUPTINFO *)uP2);
			break;
		case SYS_INTERRUPT_SETCPU:
			uResult = uP1 < 16 && uP2 < MAX_CPUS && IoApic::SetTarget(uP1, uP2);
			break;
		case SYS_PROCESS_GETID:
			uResult = CurrentProcessId();
			break;

		//Threads:
		case SYS_THREAD_CREATE:
			RequireOutput(r, uP4, sizeof(uint));
			uResult = CreateProcessThread(uP1, uP2, uP3, (uint *)uP4);
			break;
		case SYS_THREAD_EXIT:
			ExitProcessThread((int)uP1);
			break;
		case SYS_THREAD_WAIT:
			RequireOutput(r, uP3, sizeof(int));
			uResult = WaitProcessThread(uP1, uP2, (int *)uP3);
			break;
		case SYS_THREAD_WAITON:
			RequireInput(r, uP1, sizeof(uint));
			uResult = (uP1 % 4 == 0) ? WaitOnAddress(uP1, uP2, uP3) : WAITON_WOKEN;
			break;
		case SYS_THREAD_WAKE:
			WakeAddress(uP1);
			break;

		//System:
		case SYS_REBOOT:
			Scheduler::Lock(&gStorageLock); //What the write cache has goes to the disks first.
			(void)IOCache->Flush(NULL);
			Reboot();
			Hang();
			break;
		case SYS_SHUTDOWN:
			Power::ShutDown(uP1 != 0);
			break;
		case SYS_EXIT:
			ExitProcess(uP1); //Does not return.
			break;
		//Debugging:
		case SYS_DEBUG_EXPECT:
			RequireText(r, uP1, APPLICATION_MAX_PATH);
			uResult = Debugging::Expect((const char *)uP1);
			break;
		case SYS_DEBUG_WAIT:
		{
			RequireOutput(r, uP3, sizeof(DEBUGEVENT));
			DEBUGEVENT Event; //The calls have a KLOCK when they fill it in, like the next ones.
			uResult = Debugging::Wait(uP1, uP2, &Event);
			if(uResult)
			{
				*(DEBUGEVENT *)uP3 = Event;
			}
			break;
		}
		case SYS_DEBUG_CONTINUE:
		{
			RequireInput(r, uP2, sizeof(DEBUGCONTINUE));
			const DEBUGCONTINUE Continue = *(const DEBUGCONTINUE *)uP2;
			uResult = Debugging::Continue(uP1, &Continue);
			break;
		}
		case SYS_DEBUG_BREAK:
			uResult = Debugging::Break(uP1);
			break;
		case SYS_DEBUG_END:
			Debugging::End(uP1, uP2 != 0);
			break;
		case SYS_DEBUG_READ:
		case SYS_DEBUG_WRITE:
			uResult = DebugMemory(r, uP1, uP2, uP3, (uint)uP4, r->rax == SYS_DEBUG_WRITE);
			break;
		case SYS_DEBUG_GETREGISTERS:
		{
			RequireOutput(r, uP3, sizeof(DEBUGREGISTERS));
			DEBUGREGISTERS Registers;
			uResult = Debugging::GetRegisters(uP1, uP2, &Registers);
			if(uResult)
			{
				*(DEBUGREGISTERS *)uP3 = Registers;
			}
			break;
		}
		case SYS_DEBUG_SETREGISTERS:
		{
			RequireInput(r, uP3, sizeof(DEBUGREGISTERS));
			const DEBUGREGISTERS Registers = *(const DEBUGREGISTERS *)uP3;
			uResult = Debugging::SetRegisters(uP1, uP2, &Registers);
			break;
		}
		case SYS_DEBUG_LISTTHREADS:
		{
			const uint uMaxCount = (uP3 > MAX_DEBUG_THREADS) ? MAX_DEBUG_THREADS : uP3;
			RequireOutput(r, uP2, uMaxCount * sizeof(DEBUGTHREAD));
			DEBUGTHREAD *pList = (DEBUGTHREAD *)malloc(MAX_DEBUG_THREADS * sizeof(DEBUGTHREAD));
			if(pList)
			{
				uResult = Debugging::ListThreads(uP1, pList, uMaxCount);
				memcpy((void *)uP2, pList, ((uResult < uMaxCount) ? uResult : uMaxCount) * sizeof(DEBUGTHREAD));
				free(pList);
			}
			break;
		}
		case SYS_DEBUG_LISTMODULES:
		{
			const uint uMaxCount = (uP3 > BINARY_MAX_LIBRARIES + 1) ? BINARY_MAX_LIBRARIES + 1 : uP3;
			RequireOutput(r, uP2, uMaxCount * sizeof(DEBUGMODULE));
			uResult = Debugging::ListModules(uP1, (DEBUGMODULE *)uP2, uMaxCount);
			break;
		}

		case SYS_ABORT:
			RequireText(r, uP1);
			CrashProcess((const char *)uP1, r, 0); //Does not return.
			break;

		default:
			uResult = SYSCALL_INVALID;
			break;
	}

	if(bAllNetwork)
	{
		Network::UnlockAll();
	}
	if(bNetwork)
	{
		Scheduler::Unlock(&gNetworkLock);
	}
	if(bQuestion)
	{
		Scheduler::Unlock(&gNetQuestionLock);
	}
	if(bStorage)
	{
		Scheduler::Unlock(&gStorageLock);
	}
	pThread->uSysCall = NO_SYSCALL;
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
