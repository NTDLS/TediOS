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
        ends, see Consoles.h. Only threads of the first CPU change the table, and nothing in between waits.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Consoles.h"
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

static VCONSOLE gShellConsole;
static VCONSOLE *gFirstTable[FIRST_TABLE_SIZE]; //Initialize() runs before there is a heap. Later tables come from it.
static VCONSOLE **gConsoles;		//By index, NULL where there is none. The first one is gShellConsole.
static uint gTableSize;
static VCONSOLE *gFront = &gShellConsole;
static WAITQUEUE gFrontQueue;		//Woken after every switch.
static WAITQUEUE gHostQueue;		//Woken when a hosted console changed, whichever it is.
static WAITQUEUE gSwitchQueue;		//Wakes the thread that switches.
static volatile int gRequested = -1; //The console that RequestSwitch() asked for.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Consoles::Initialize(void)
{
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
	VCONSOLE *pConsole = Get(CurrentProcess()->uConsole);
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
	return !Scheduler::CanWait() || (Current() == gFront && !gFront->pDesktop);
}

bool Consoles::WaitForFront(void)
{
	uint uSeen = gFrontQueue.uGeneration;
	while(!IsFront())
	{
		if(CurrentProcess()->bKilled || Scheduler::Wait(&gFrontQueue, uSeen, WAIT_FOREVER, true) == WAKE_KILLED)
		{
			return false;
		}
		uSeen = gFrontQueue.uGeneration;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

VCONSOLE *Consoles::Allocate(void)
{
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

//Only for a console that is not in front, and whose process exited.
static void FreeConsole(VCONSOLE *pConsole)
{
	Consoles::StopGraphics(pConsole);
	pConsole->Text.EndHosting();
	gConsoles[pConsole->uIndex] = NULL;
	free(pConsole);
}

void Consoles::Release(VCONSOLE *pConsole, bool bKeep)
{
	if(pConsole != &gShellConsole)
	{
		pConsole->bInUse = false;
		pConsole->pForeground = NULL;
		if(!bKeep)
		{
			Dismiss(pConsole);
		}
	}
}

void Consoles::Dismiss(VCONSOLE *pConsole)
{
	if(pConsole != &gShellConsole && !pConsole->bInUse && pConsole != gFront)
	{
		FreeConsole(pConsole); //In front, it goes when it leaves the front.
	}
}

uint Consoles::TableSize(void)
{
	return gTableSize;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Consoles::RequestSwitch(uint uIndex)
{
	gRequested = uIndex; //Switch() checks that it still exists.
	Scheduler::WakeAll(&gSwitchQueue);
}

void Consoles::Break(void)
{
	//On a desktop, the process that is looked at: the one of the active window, which may have a console of its own.
	VCONSOLE *pConsole = gFront;
	PROCESS *pProcess = gFront->pForeground;
	const uint uActive = Desktops::ActiveProcess(gFront);
	PROCESS *pActive = uActive ? FindProcess(uActive) : NULL;
	VCONSOLE *pActiveConsole = pActive ? Get(pActive->uConsole) : NULL;
	if(pActiveConsole)
	{
		pConsole = pActiveConsole;
		pProcess = pActive;
	}
	pConsole->bBreak = true;
	InterruptProcess(pProcess); //Ends the waits of its threads for the network, a key or a timeout.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Consoles::StopGraphics(VCONSOLE *pConsole)
{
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
bool Consoles::WaitForGraphics(void)
{
	if(Current()->bHosted)
	{
		RequestSwitch(Current()->uIndex);
	}
	return WaitForFront();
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
	if(pOptions)
	{
		pConsole->bTextOnly = pOptions->bTextOnly;
		if(pOptions->uWidth && pOptions->uHeight && pOptions->bTextOnly)
		{
			(void)pConsole->Text.SetSize(pOptions->uWidth, pOptions->uHeight);
		}
	}
	pConsole->bHosted = true;
	pConsole->uHostId = CurrentProcessId();
	pConsole->uHome = Desktops::CurrentConsole();
	pConsole->uResult = PROCESS_RUNNING;
	pConsole->Text.StartHosting();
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
	if(!pConsole->bInUse || pConsole->uKeyCount == HOSTED_KEYS)
	{
		return false;
	}
	memcpy(&pConsole->Keys[pConsole->uKeyCount++], pKey, sizeof(KEYPRESS));
	PS2Controller::WakeWaiters();
	return true;
}

bool Consoles::TakeHostedKey(VCONSOLE *pConsole, KEYPRESS *pKey)
{
	if(pConsole->uKeyCount == 0)
	{
		return false;
	}
	memcpy(pKey, &pConsole->Keys[0], sizeof(KEYPRESS));
	pConsole->uKeyCount--;
	memmove(&pConsole->Keys[0], &pConsole->Keys[1], pConsole->uKeyCount * sizeof(KEYPRESS));
	return true;
}

void Consoles::BreakHosted(VCONSOLE *pConsole)
{
	pConsole->bBreak = true;
	pConsole->uKeyCount = 0; //What was typed before it is not wanted any more.
	InterruptProcess(pConsole->pForeground);
}

void Consoles::TellHost(uint uIndex)
{
	VCONSOLE *pConsole = Get(uIndex);
	if(pConsole && pConsole->uHostId)
	{
		if(!pConsole->bTextOnly)
		{
			Desktops::ConsoleChanged(pConsole->uHostId, pConsole->uProcessId);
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
		VCONSOLE *pConsole = FindHosted(uProcessId);
		if(!pConsole)
		{
			return false;
		}
		if(pConsole->Text.HasChanged() || pConsole->uResult != PROCESS_RUNNING)
		{
			return true;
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
	RequestSwitch(Get(pConsole->uHome) ? pConsole->uHome : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Takes the console in front off the screen, and puts another one on it. The keys and mouse events that were not read
//	yet belong to the old one, so they are dropped.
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
	KBD->ClearKeys();

	if(pNew->uGraphicsWidth && Graphics->Start(pNew->uGraphicsWidth, pNew->uGraphicsHeight))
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
	for(;;)
	{
		uint uSeen = gSwitchQueue.uGeneration;
		while(gRequested < 0)
		{
			(void)Scheduler::Wait(&gSwitchQueue, uSeen, WAIT_FOREVER, false);
			uSeen = gSwitchQueue.uGeneration;
		}
		VCONSOLE *pConsole = Consoles::Get((uint)gRequested);
		gRequested = -1;
		if(pConsole)
		{
			Switch(pConsole);
		}
	}
}

bool Consoles::StartSwitching(void)
{
	return Scheduler::CreateThread("Consoles", SwitchThread, NULL, SWITCH_STACK_SIZE) != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Interrupts are off. Whatever the console in front was doing is lost, nothing will run after this anyway.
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
	pConsole->Text.Attach();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
