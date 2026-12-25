////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CONSOLES_CPP_
#define _CONSOLES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Virtual consoles, see Consoles.h.

    The console in front owns the screen: its text is in video memory, or it is in graphics mode. The others write to
        their own copy. A switch takes the old one off the screen (a graphics console copies the screen first) and puts
        the new one on it. It runs in the "Consoles" thread, which RequestSwitch() wakes.
    gConsoles is a table that grows. A console is made when a process is started, and freed when its process
        ends, see Consoles.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Consoles.h"
#include "../Core/Clipboard.h"
#include "GraphicsScreen.h"
#include "Keyboard.h"
#include "Mouse.h"
#include "PS2Controller.h"
#include "SerialPort.h"
#include "Timer.H"
#include "../Desktop/Desktops.h"

#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SWITCH_STACK_SIZE	16384
#define FIRST_TABLE_SIZE	4
#define NO_REQUEST			0xFFFFFFFFu

MUTEX gDisplayLock;

static VCONSOLE gShellConsole;
static VCONSOLE *gFirstTable[FIRST_TABLE_SIZE]; //Initialize() runs before there is a heap. Later tables come from it.
static VCONSOLE **gConsoles;		//By index, NULL where there is none. The first one is gShellConsole.
static uint gTableSize;
static VCONSOLE * volatile gFront = &gShellConsole;
static WAITQUEUE gFrontQueue;		//Woken after every switch.
static WAITQUEUE gHostQueue;		//Woken when a hosted console changed, whichever it is.
static WAITQUEUE gSwitchQueue;		//Wakes the thread that switches.
static volatile uint gRequested = NO_REQUEST; //The console that RequestSwitch() asked for.
static volatile uint gBreakAsked;	//CTRL+C

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Consoles::Initialize(void)
{
	KLock_Init(&gInputLock, "input", LOCK_RANK_INPUT);
	memset(&gShellConsole, 0, sizeof(gShellConsole));
	if(!gShellConsole.Text.Initialize(0))
	{
		return false;
	}
	gShellConsole.bInUse = true;
	gConsoles = gFirstTable;
	gTableSize = FIRST_TABLE_SIZE;
	gConsoles[0] = &gShellConsole;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

VCONSOLE *Consoles::Current(void)
{
	VCONSOLE *pConsole = CurrentProcess()->pConsole;
	return pConsole ? pConsole : &gShellConsole;
}

VCONSOLE *Consoles::Front(void)
{
	return gFront;
}

VCONSOLE *Consoles::Get(uint uIndex)
{
	return (uIndex < gTableSize) ? gConsoles[uIndex] : NULL;
}

TextConsole *CurrentTextConsole(void)
{
	return &Consoles::Current()->Text;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//On a desktop, its processes never own the keyboard, mouse or screen: they wait as if they were in the background.
bool Consoles::IsFront(void)
{
	const VCONSOLE *pCurrent = Current(); //Nobody frees this one, so also not the one in front if it is the same.
	return !Scheduler::CanWait() || (pCurrent == gFront && !pCurrent->pDesktop);
}

static bool WaitForFront(void)
{
	uint uSeen = gFrontQueue.uGeneration;
	while(!Consoles::IsFront())
	{
		if(CurrentProcess()->bKilled || Scheduler::Wait(&gFrontQueue, uSeen, WAIT_FOREVER, true) == WAKE_KILLED)
		{
			return false;
		}
		uSeen = gFrontQueue.uGeneration;
	}
	return true;
}

bool Consoles::LockFront(void)
{
	while(WaitForFront())
	{
		Scheduler::Lock(&gDisplayLock);
		if(IsFront())
		{
			return true;
		}
		Scheduler::Unlock(&gDisplayLock); //Another one came to the front in between.
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

VCONSOLE *Consoles::Allocate(void)
{
	MutexGuard Guard(&gDisplayLock);
	uint uIndex = 1;
	while(uIndex < gTableSize && gConsoles[uIndex])
	{
		uIndex++;
	}
	if(uIndex == gTableSize) //Full: twice the size.
	{
		VCONSOLE **pTable = (VCONSOLE **)calloc(gTableSize * 2, sizeof(VCONSOLE *));
		if(!pTable)
		{
			return NULL;
		}
		memcpy(pTable, gConsoles, gTableSize * sizeof(VCONSOLE *));
		if(gConsoles != gFirstTable)
		{
			free(gConsoles);
		}
		gConsoles = pTable;
		gTableSize *= 2;
	}

	VCONSOLE *pConsole = (VCONSOLE *)calloc(1, sizeof(VCONSOLE));
	if(!pConsole)
	{
		return NULL;
	}
	pConsole->uIndex = uIndex;
	pConsole->bInUse = true;
	pConsole->Text.InitializeLike(uIndex, &gShellConsole.Text);
	pConsole->Text.SetColor(WHITE, BLACK);
	pConsole->Text.HideCursor();
	pConsole->Text.Clear();
	gConsoles[uIndex] = pConsole;
	return pConsole;
}

//Only for a console that is not in front, and whose process exited. With gDisplayLock.
static void FreeConsole(VCONSOLE *pConsole)
{
	Consoles::StopGraphics(pConsole);
	pConsole->Text.EndHosting();
	Clipboard::StopPaste(pConsole);
	gConsoles[pConsole->uIndex] = NULL;
	free(pConsole);
}

void Consoles::Release(VCONSOLE *pConsole, bool bKeep)
{
	MutexGuard Guard(&gDisplayLock);
	if(pConsole != &gShellConsole)
	{
		pConsole->bInUse = false;
		if(!bKeep)
		{
			Dismiss(pConsole);
		}
	}
}

void Consoles::Dismiss(VCONSOLE *pConsole)
{
	MutexGuard Guard(&gDisplayLock);
	if(pConsole != &gShellConsole && !pConsole->bInUse && pConsole != gFront)
	{
		FreeConsole(pConsole); //In front, it goes when it leaves the front.
	}
}

void Consoles::RequestSwitch(uint uIndex)
{
	gRequested = uIndex; //Switch() checks that it still exists.
	Scheduler::WakeAll(&gSwitchQueue);
}

void Consoles::Break(void)
{
	gBreakAsked = 1;
	Scheduler::WakeAll(&gSwitchQueue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Consoles::StopGraphics(VCONSOLE *pConsole)
{
	MutexGuard Guard(&gDisplayLock);
	if(pConsole->uGraphicsWidth == 0)
	{
		return;
	}
	if(pConsole == gFront)
	{
		Graphics->SetTextMode();
		pConsole->Text.Attach();
	}
	if(pConsole->pSaved)
	{
		free(pConsole->pSaved); //free(NULL) is not allowed in the kernel.
		pConsole->pSaved = NULL;
	}
	pConsole->uGraphicsWidth = 0;
	pConsole->uGraphicsHeight = 0;
	pConsole->bPointer = false;
	if(pConsole->bHosted)
	{
		pConsole->Text.Changed();
		if(pConsole == gFront)
		{
			ShowHome(pConsole);
		}
	}
}

//Always asks for it: the switch back of the last graphics may still have to come.
bool Consoles::LockForGraphics(void)
{
	if(Current()->bHosted)
	{
		RequestSwitch(Current()->uIndex);
	}
	return LockFront();
}

bool Consoles::StartGraphics(uint uWidth, uint uHeight)
{
	if(!CanUseGraphics() || !LockForGraphics())
	{
		return false;
	}

	//Its text continues in memory while it is in graphics mode.
	VCONSOLE *pConsole = Current();
	pConsole->Text.Detach();
	const bool bStarted = Graphics->Start(uWidth, uHeight);
	GRAPHICSMODE Mode;
	if(bStarted)
	{
		GraphicsStarted(uWidth, uHeight);
	}
	else if(!Graphics->GetCurrentMode(&Mode))
	{
		pConsole->uGraphicsWidth = 0;
		pConsole->Text.Attach();
		if(pConsole->bHosted)
		{
			ShowHome(pConsole);
		}
	}
	Scheduler::Unlock(&gDisplayLock);
	return bStarted;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Consoles::GraphicsStarted(uint uWidth, uint uHeight)
{
	VCONSOLE *pConsole = Current();
	pConsole->uGraphicsWidth = uWidth;
	pConsole->uGraphicsHeight = uHeight;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Hosted consoles.

void Consoles::StartHosting(VCONSOLE *pConsole, const SYSCONSOLESTART *pOptions)
{
	MutexGuard Guard(&gDisplayLock);
	if(pOptions)
	{
		pConsole->bTextOnly = pOptions->bTextOnly;
		if(pOptions->uWidth && pOptions->uHeight)
		{
			(void)pConsole->Text.SetSize(pOptions->uWidth, pOptions->uHeight);
		}
	}
	if(!pConsole->bTextOnly)
	{
		Desktops::NeedEvents(); //It is told about every change.
	}
	pConsole->bHosted = true;
	pConsole->uHostId = CurrentProcessId();
	pConsole->uHome = Desktops::CurrentConsole();
	pConsole->uResult = PROCESS_RUNNING;
	pConsole->Text.StartHosting(pConsole);
}

VCONSOLE *Consoles::FindHosted(uint uProcessId)
{
	const uint uHostId = CurrentProcessId();
	for(uint uIndex = 1; uIndex < gTableSize; uIndex++)
	{
		VCONSOLE *pConsole = gConsoles[uIndex];
		if(pConsole && pConsole->uHostId == uHostId && pConsole->uProcessId == uProcessId && uHostId)
		{
			return pConsole;
		}
	}
	return NULL;
}

bool Consoles::SendKey(VCONSOLE *pConsole, const KEYPRESS *pKey)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	const bool bRoom = pConsole->bInUse && pConsole->uKeyCount < HOSTED_KEYS;
	if(bRoom)
	{
		memcpy(&pConsole->Keys[pConsole->uKeyCount++], pKey, sizeof(KEYPRESS));
	}
	KLock_Release(&gInputLock, uFlags);
	if(bRoom)
	{
		PS2Controller::WakeWaiters();
	}
	return bRoom;
}

bool Consoles::TakeHostedKey(VCONSOLE *pConsole, KEYPRESS *pKey)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	const bool bKey = pConsole->uKeyCount > 0;
	if(bKey)
	{
		memcpy(pKey, &pConsole->Keys[0], sizeof(KEYPRESS));
		pConsole->uKeyCount--;
		memmove(&pConsole->Keys[0], &pConsole->Keys[1], pConsole->uKeyCount * sizeof(KEYPRESS));
	}
	KLock_Release(&gInputLock, uFlags);
	return bKey;
}

void Consoles::BreakHosted(VCONSOLE *pConsole)
{
	if(PassBreakAsKey(pConsole))
	{
		return;
	}
	const uint uFlags = KLock_Acquire(&gInputLock);
	pConsole->uKeyCount = 0; //What was typed before it is not wanted any more.
	KLock_Release(&gInputLock, uFlags);
	Clipboard::StopPaste(pConsole);
	BreakConsole(pConsole, 0);
}

void Consoles::TellHost(VCONSOLE *pConsole)
{
	const uint uHostId = pConsole->uHostId; //The host can end meanwhile. Then nobody gets the event.
	if(uHostId)
	{
		if(!pConsole->bTextOnly)
		{
			Desktops::ConsoleChanged(uHostId, pConsole->uProcessId);
		}
		Scheduler::WakeAll(&gHostQueue);
	}
}

//The console can be freed while it waits, so it is looked up each time.
bool Consoles::WaitForChange(uint uProcessId, uint uTimeout)
{
	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uSeen = gHostQueue.uGeneration;
		{
			MutexGuard Guard(&gDisplayLock);
			VCONSOLE *pConsole = FindHosted(uProcessId);
			if(!pConsole)
			{
				return false;
			}
			if(pConsole->Text.HasChanged() || pConsole->uResult != PROCESS_RUNNING)
			{
				return true;
			}
		}
		const uint uPassed = GetTickCount() - uStart;
		if(uTimeout != WAIT_FOREVER && uPassed >= uTimeout)
		{
			return false;
		}
		if(Scheduler::Wait(&gHostQueue, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uPassed, true) == WAKE_KILLED)
		{
			return false;
		}
	}
}

bool Consoles::CanUseGraphics(void)
{
	return !Current()->bTextOnly && !Current()->pPipe;
}

void Consoles::CloseHost(uint uProcessId)
{
	MutexGuard Guard(&gDisplayLock);
	for(uint uIndex = 1; uIndex < gTableSize; uIndex++)
	{
		VCONSOLE *pConsole = gConsoles[uIndex];
		if(pConsole && pConsole->uHostId == uProcessId)
		{
			pConsole->uHostId = 0;
			if(pConsole->bInUse)
			{
				(void)KillProcess(pConsole->uProcessId);
			}
			else{
				Dismiss(pConsole);
			}
		}
	}
}

void Consoles::ShowHome(VCONSOLE *pConsole)
{
	MutexGuard Guard(&gDisplayLock);
	RequestSwitch(Get(pConsole->uHome) ? pConsole->uHome : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Takes the console in front off the screen, and puts another one on it. The keys and mouse events that were not read
//	yet belong to the old one, so they are dropped. With gDisplayLock.
static void Switch(VCONSOLE *pNew)
{
	VCONSOLE *pOld = gFront;
	if(pNew == pOld)
	{
		return;
	}

	Mouse->EndCapture();
	if(pOld->uGraphicsWidth)
	{
		pOld->bPointer = Graphics->IsPointerShown();
		Graphics->ShowPointer(false);
		//Without memory, the process gets an empty screen back. A desktop draws itself again.
		pOld->pSaved = pOld->pDesktop ? NULL : (byte *)malloc(Graphics->ScreenBytes());
		if(pOld->pSaved)
		{
			Graphics->SaveScreen(pOld->pSaved);
		}
		Graphics->SetTextMode();
	}
	else{
		pOld->Text.Detach();
	}

	gFront = pNew;
	Desktops::FrontChanged();
	KBD->ClearKeys();

	if(pNew->uGraphicsWidth && (pNew->pDesktop ? Graphics->StartAny(pNew->uGraphicsWidth, pNew->uGraphicsHeight)
		: Graphics->Start(pNew->uGraphicsWidth, pNew->uGraphicsHeight)))
	{
		if(pNew->pSaved)
		{
			Graphics->RestoreScreen(pNew->pSaved);
		}
		Desktops::ConsoleShown(pNew); //Nothing for a console without a desktop.
		Graphics->ShowPointer(pNew->bPointer);
	}
	else{
		pNew->uGraphicsWidth = 0; //The mode could not be set again: the process gets text mode.
		pNew->Text.Attach();
	}
	if(pNew->pSaved)
	{
		free(pNew->pSaved);
		pNew->pSaved = NULL;
	}

	Serial->Log("Console %u is in front", pNew->uIndex);
	if(!pOld->bInUse && pOld != &gShellConsole)
	{
		FreeConsole(pOld); //Its process exited while it was in front.
	}
	Scheduler::WakeAll(&gFrontQueue);
	PS2Controller::WakeWaiters(); //Processes that wait for input look again whether they are in front.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SwitchThread(void *pArgument)
{
	(void)Bkl::ReleaseAll(); //gDisplayLock is enough.
	for(;;)
	{
		uint uSeen = gSwitchQueue.uGeneration;
		while(gRequested == NO_REQUEST && !gBreakAsked)
		{
			(void)Scheduler::Wait(&gSwitchQueue, uSeen, WAIT_FOREVER, false);
			uSeen = gSwitchQueue.uGeneration;
		}

		MutexGuard Guard(&gDisplayLock);
		if(AtomicExchange(&gBreakAsked, 0))
		{
			//On a desktop, the process that is looked at: the one of the active form, which may have a console of its own.
			Clipboard::StopPaste(gFront);
			BreakConsole(gFront, Desktops::ActiveProcess(gFront));
		}
		VCONSOLE *pConsole = Consoles::Get(AtomicExchange(&gRequested, NO_REQUEST));
		if(pConsole)
		{
			Switch(pConsole);
		}
	}
}

bool Consoles::StartSwitching()
{
	return Scheduler::CreateThread("Consoles", SwitchThread, NULL, SWITCH_STACK_SIZE) != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Interrupts are off, and the locks do nothing. Whatever the console in front was doing is lost, nothing will run after this anyway.
void Consoles::Panic(void)
{
	VCONSOLE *pConsole = Current();
	if(gFront->uGraphicsWidth)
	{
		Graphics->SetTextMode();
		gFront->uGraphicsWidth = 0;
	}
	if(pConsole != gFront)
	{
		gFront->Text.Detach();
		gFront = pConsole;
	}
	pConsole->uGraphicsWidth = 0;
	pConsole->Text.UseScreenSize();
	pConsole->Text.Attach();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
