////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOPS_CPP_
#define _DESKTOPS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktops, see Desktops.h.

    Each desktop has an image of its whole screen (pScreen). A change combines the part of the screen that it touched
        in that image, the background color and then every visible window from the bottom up, and copies that part to
        the screen if the console of the desktop is in front (Compose()).
    The windows of a desktop are in one list from the bottom up, in three layers: WINDOW_BOTTOM, normal, WINDOW_TOPMOST.
    The input thread waits until the console in front is a desktop and has a key or mouse event, and puts it in the
        queue of the program of the window it is for.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Desktops.h"

#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/Mouse.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INPUT_STACK_SIZE	8192
#define MAX_EVENTS			64		//In the queue of one program. Then the oldest ones are dropped.
#define MAX_WINDOW_SIZE		4096	//Width and height, in pixels.

#define LAYER_BOTTOM		0
#define LAYER_NORMAL		1
#define LAYER_TOPMOST		2

struct _tag_Desktop;

typedef struct _tag_Kernel_Window {
	uint uId;
	uint uProgramId;
	struct _tag_Desktop *pDesktop;
	int iX;
	int iY;
	uint uWidth;
	uint uHeight;
	uint uFlags;				//WINDOW_*
	uint uState;				//WINDOWSTATE_*
	char sTitle[WINDOW_TITLE_SIZE];
	uint *pPixels;				//uWidth * uHeight, line by line.
	struct _tag_Kernel_Window *pAbove; //The next one up, NULL for the top one.
} KWINDOW;

typedef struct _tag_Desktop {
	uint uId;
	uint uOwnerId;
	VCONSOLE *pConsole;
	uint uWidth;
	uint uHeight;
	uint uColor;				//Of the background.
	int iWorkX;					//What maximized windows get, see SYS_DESKTOP_SETWORKAREA.
	int iWorkY;
	uint uWorkWidth;
	uint uWorkHeight;
	uint *pScreen;				//The whole screen, as Compose() made it.
	KWINDOW *pBottom;			//All windows, from the bottom up.
	KWINDOW *pActive;			//Gets the keys, NULL if no window can be seen.
	KWINDOW *pCapture;			//Gets the mouse while a button is down.
	KWINDOW *pHover;			//The window under the pointer, for WINDOWEVENT_MOUSELEAVE.
	struct _tag_Desktop *pNext;
} DESKTOP;

typedef struct _tag_Event_Queue {
	uint uProgramId;
	WINDOWEVENT Events[MAX_EVENTS]; //The oldest one first.
	uint uCount;
	WAITQUEUE Queue;			//Woken for every new event.
	struct _tag_Event_Queue *pNext;
} EVENTQUEUE;

static DESKTOP *gDesktops;
static EVENTQUEUE *gQueues;
static uint gNextDesktopId = 1;
static uint gNextWindowId = 1;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Finding things.

static DESKTOP *FindDesktop(uint uId)
{
	DESKTOP *pDesktop = gDesktops;
	while(pDesktop && pDesktop->uId != uId)
	{
		pDesktop = pDesktop->pNext;
	}
	return pDesktop;
}

static DESKTOP *CurrentDesktop(void)
{
	const uint uId = CurrentProcess()->uDesktop;
	return uId ? FindDesktop(uId) : NULL;
}

static KWINDOW *FindWindow(uint uId)
{
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		for(KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
		{
			if(pWindow->uId == uId)
			{
				return pWindow;
			}
		}
	}
	return NULL;
}

//A window that the current program may change: its own, or with bOwner any window of the desktop it owns.
static KWINDOW *GetWindow(uint uId, bool bOwner)
{
	KWINDOW *pWindow = FindWindow(uId);
	if(!pWindow)
	{
		return NULL;
	}
	const uint uProgramId = CurrentProcessId();
	if(pWindow->uProgramId == uProgramId || (bOwner && pWindow->pDesktop->uOwnerId == uProgramId))
	{
		return pWindow;
	}
	return NULL;
}

static bool IsVisible(const KWINDOW *pWindow)
{
	return pWindow->uState == WINDOWSTATE_NORMAL || pWindow->uState == WINDOWSTATE_MAXIMIZED;
}

static uint LayerOf(const KWINDOW *pWindow)
{
	return (pWindow->uFlags & WINDOW_BOTTOM) ? LAYER_BOTTOM : (pWindow->uFlags & WINDOW_TOPMOST) ? LAYER_TOPMOST : LAYER_NORMAL;
}

static void CopyTitle(char *sOut, const char *sIn)
{
	uint uLength = 0;
	while(sIn[uLength] && uLength < WINDOW_TITLE_SIZE - 1)
	{
		sOut[uLength] = sIn[uLength];
		uLength++;
	}
	sOut[uLength] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Events.

static EVENTQUEUE *GetQueue(uint uProgramId, bool bCreate)
{
	EVENTQUEUE *pQueue = gQueues;
	while(pQueue && pQueue->uProgramId != uProgramId)
	{
		pQueue = pQueue->pNext;
	}
	if(!pQueue && bCreate)
	{
		pQueue = (EVENTQUEUE *)calloc(1, sizeof(EVENTQUEUE));
		if(pQueue)
		{
			pQueue->uProgramId = uProgramId;
			pQueue->pNext = gQueues;
			gQueues = pQueue;
		}
	}
	return pQueue;
}

static bool IsMove(const WINDOWEVENT *pEvent)
{
	return pEvent->uType == WINDOWEVENT_MOUSE && pEvent->Mouse.uChanged == 0 && pEvent->Mouse.iWheel == 0;
}

//Puts an event in the queue of a program. Movements of the mouse in a row become one event.
static void Post(uint uProgramId, const WINDOWEVENT *pEvent)
{
	EVENTQUEUE *pQueue = GetQueue(uProgramId, true);
	if(!pQueue)
	{
		return; //Without memory, the event is lost.
	}

	WINDOWEVENT *pLast = (pQueue->uCount > 0) ? &pQueue->Events[pQueue->uCount - 1] : NULL;
	if(pLast && IsMove(pLast) && IsMove(pEvent) && pLast->uWindow == pEvent->uWindow)
	{
		memcpy(pLast, pEvent, sizeof(WINDOWEVENT));
	}
	else{
		if(pQueue->uCount == MAX_EVENTS)
		{
			pQueue->uCount--;
			memmove(&pQueue->Events[0], &pQueue->Events[1], pQueue->uCount * sizeof(WINDOWEVENT));
		}
		memcpy(&pQueue->Events[pQueue->uCount++], pEvent, sizeof(WINDOWEVENT));
	}
	Scheduler::WakeAll(&pQueue->Queue);
}

static void PostSimple(const KWINDOW *pWindow, uint uType, uint uData)
{
	WINDOWEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = uType;
	Event.uWindow = pWindow->uId;
	Event.uData = uData;
	Post(pWindow->uProgramId, &Event);
}

//Tells the owner of the desktop that something about one of its windows changed, for the taskbar.
static void NotifyOwner(const DESKTOP *pDesktop, uint uWindow)
{
	WINDOWEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = WINDOWEVENT_DESKTOP;
	Event.uWindow = uWindow;
	Post(pDesktop->uOwnerId, &Event);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

//Combines a part of the screen from the background and the visible windows, and shows it if the desktop is in front.
extern "C" uint gTempA, gTempB, gTempN; uint gTempA, gTempB, gTempN;	//TEMP
static uint TempMicro(void) { uint uLow, uHigh; __asm__ __volatile__ ("rdtsc" : "=a"(uLow), "=d"(uHigh)); return (uLow >> 11) | (uHigh << 21); }	//TEMP
static void Compose(DESKTOP *pDesktop, int iX, int iY, int iWidth, int iHeight)
{
	const uint uT0 = TempMicro();	//TEMP
	int iRight = iX + iWidth;
	int iBottom = iY + iHeight;
	iX = (iX < 0) ? 0 : iX;
	iY = (iY < 0) ? 0 : iY;
	iRight = (iRight > (int)pDesktop->uWidth) ? (int)pDesktop->uWidth : iRight;
	iBottom = (iBottom > (int)pDesktop->uHeight) ? (int)pDesktop->uHeight : iBottom;
	if(iX >= iRight || iY >= iBottom)
	{
		return;
	}

	//Nothing under a window that covers the whole area can be seen: start with the highest of them.
	KWINDOW *pFirst = NULL;
	for(KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
	{
		if(IsVisible(pWindow) && pWindow->iX <= iX && pWindow->iY <= iY
			&& pWindow->iX + (int)pWindow->uWidth >= iRight && pWindow->iY + (int)pWindow->uHeight >= iBottom)
		{
			pFirst = pWindow;
		}
	}

	for(int iLine = iY; iLine < iBottom && !pFirst; iLine++)
	{
		uint *pPixel = pDesktop->pScreen + iLine * pDesktop->uWidth + iX;
		for(int iColumn = iX; iColumn < iRight; iColumn++)
		{
			*pPixel++ = pDesktop->uColor;
		}
	}

	for(KWINDOW *pWindow = pFirst ? pFirst : pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
	{
		if(!IsVisible(pWindow))
		{
			continue;
		}
		const int iLeft = (pWindow->iX > iX) ? pWindow->iX : iX;
		const int iTop = (pWindow->iY > iY) ? pWindow->iY : iY;
		const int iEnd = (pWindow->iX + (int)pWindow->uWidth < iRight) ? pWindow->iX + (int)pWindow->uWidth : iRight;
		const int iLast = (pWindow->iY + (int)pWindow->uHeight < iBottom) ? pWindow->iY + (int)pWindow->uHeight : iBottom;
		if(iLeft >= iEnd)
		{
			continue; //Left or right of the area: the width would be negative.
		}
		for(int iLine = iTop; iLine < iLast; iLine++)
		{
			memcpy(pDesktop->pScreen + iLine * pDesktop->uWidth + iLeft,
				pWindow->pPixels + (iLine - pWindow->iY) * pWindow->uWidth + (iLeft - pWindow->iX),
				(iEnd - iLeft) * sizeof(uint));
		}
	}

	if(pDesktop->pConsole == Consoles::Front())
	{
		GRAPHICSIMAGE Image;
		Image.pPixels = pDesktop->pScreen;
		Image.uX = iX;
		Image.uY = iY;
		Image.uWidth = iRight - iX;
		Image.uHeight = iBottom - iY;
		if(Graphics->IsValid(&Image))
		{
			const uint uT1 = TempMicro();	//TEMP
			Graphics->Draw(&Image);
			if(iWidth > 900) { gTempA += uT1 - uT0; gTempB += TempMicro() - uT1; if(++gTempN == 100) { Serial->Log("compose %u draw %u", gTempA / 100, gTempB / 100); gTempA = gTempB = gTempN = 0; } }	//TEMP
		}
	}
}

static void ComposeWindow(KWINDOW *pWindow)
{
	Compose(pWindow->pDesktop, pWindow->iX, pWindow->iY, pWindow->uWidth, pWindow->uHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The list of windows.

static void Unlink(KWINDOW *pWindow)
{
	for(KWINDOW **ppLink = &pWindow->pDesktop->pBottom; *ppLink; ppLink = &(*ppLink)->pAbove)
	{
		if(*ppLink == pWindow)
		{
			*ppLink = pWindow->pAbove;
			break;
		}
	}
	pWindow->pAbove = NULL;
}

//Puts it on top of the windows of its layer.
static void LinkOnTop(KWINDOW *pWindow)
{
	const uint uLayer = LayerOf(pWindow);
	KWINDOW **ppLink = &pWindow->pDesktop->pBottom;
	while(*ppLink && LayerOf(*ppLink) <= uLayer)
	{
		ppLink = &(*ppLink)->pAbove;
	}
	pWindow->pAbove = *ppLink;
	*ppLink = pWindow;
}

static void SetActive(DESKTOP *pDesktop, KWINDOW *pWindow)
{
	if(pDesktop->pActive == pWindow)
	{
		return;
	}
	if(pDesktop->pActive)
	{
		if(Mouse->Captor() == pDesktop->pActive->uProgramId)
		{
			Mouse->EndCapture();
		}
		PostSimple(pDesktop->pActive, WINDOWEVENT_DEACTIVATED, 0);
	}
	pDesktop->pActive = pWindow;
	if(pWindow)
	{
		PostSimple(pWindow, WINDOWEVENT_ACTIVATED, 0);
		NotifyOwner(pDesktop, pWindow->uId);
	}
}

//After the active window was hidden or closed: the highest visible normal window, else the highest visible one.
static void PickActive(DESKTOP *pDesktop)
{
	KWINDOW *pNormal = NULL;	//The highest visible normal window.
	KWINDOW *pAny = NULL;		//The highest visible window.
	for(KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
	{
		if(IsVisible(pWindow) && !(pWindow->uFlags & WINDOW_NOACTIVATE))
		{
			pAny = pWindow;
			pNormal = (LayerOf(pWindow) == LAYER_NORMAL) ? pWindow : pNormal;
		}
	}
	SetActive(pDesktop, pNormal ? pNormal : pAny);
}

static void BringToTop(KWINDOW *pWindow)
{
	Unlink(pWindow);
	LinkOnTop(pWindow);
	ComposeWindow(pWindow);
	if(!(pWindow->uFlags & WINDOW_NOACTIVATE))
	{
		SetActive(pWindow->pDesktop, pWindow);
	}
}

//It goes away: its desktop forgets it. Does not free it.
static void Forget(KWINDOW *pWindow)
{
	DESKTOP *pDesktop = pWindow->pDesktop;
	Unlink(pWindow);
	if(pDesktop->pCapture == pWindow)
	{
		pDesktop->pCapture = NULL;
	}
	if(pDesktop->pHover == pWindow)
	{
		pDesktop->pHover = NULL;
	}
	if(pDesktop->pActive == pWindow)
	{
		pDesktop->pActive = NULL;
		PickActive(pDesktop);
	}
}

static void FreeWindow(KWINDOW *pWindow)
{
	DESKTOP *pDesktop = pWindow->pDesktop;
	const uint uId = pWindow->uId;
	Forget(pWindow);
	ComposeWindow(pWindow);
	free(pWindow->pPixels);
	free(pWindow);
	NotifyOwner(pDesktop, uId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Input.

static KWINDOW *WindowAt(DESKTOP *pDesktop, int iX, int iY)
{
	KWINDOW *pFound = NULL;
	for(KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
	{
		if(IsVisible(pWindow) && iX >= pWindow->iX && iY >= pWindow->iY
			&& iX < pWindow->iX + (int)pWindow->uWidth && iY < pWindow->iY + (int)pWindow->uHeight)
		{
			pFound = pWindow; //The last one is the highest.
		}
	}
	return pFound;
}

static void RouteMouse(DESKTOP *pDesktop, const MOUSEEVENT *pMouse)
{
	KWINDOW *pTarget = pDesktop->pCapture ? pDesktop->pCapture : WindowAt(pDesktop, pMouse->iX, pMouse->iY);
	if(Mouse->Captor() && pDesktop->pActive)
	{
		pTarget = pDesktop->pActive; //The pointer is hidden, wherever it is.
	}

	if(!pDesktop->pCapture && pDesktop->pHover != pTarget)
	{
		if(pDesktop->pHover)
		{
			PostSimple(pDesktop->pHover, WINDOWEVENT_MOUSELEAVE, 0);
		}
		pDesktop->pHover = pTarget;
	}
	if(!pTarget)
	{
		if(pMouse->uChanged & pMouse->uButtons)
		{
			SetActive(pDesktop, NULL); //A click on the empty desktop, which closes menus.
		}
		return;
	}

	if((pMouse->uChanged & pMouse->uButtons) && !pDesktop->pCapture)
	{
		pDesktop->pCapture = pTarget;
		if(pDesktop->pActive != pTarget || pTarget->pAbove)
		{
			BringToTop(pTarget);
		}
	}

	WINDOWEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = WINDOWEVENT_MOUSE;
	Event.uWindow = pTarget->uId;
	memcpy(&Event.Mouse, pMouse, sizeof(MOUSEEVENT));
	Event.iScreenX = pMouse->iX;
	Event.iScreenY = pMouse->iY;
	Event.Mouse.iX -= pTarget->iX;
	Event.Mouse.iY -= pTarget->iY;
	Post(pTarget->uProgramId, &Event);

	if(pMouse->uButtons == 0)
	{
		pDesktop->pCapture = NULL;
	}
}

static void RouteKey(DESKTOP *pDesktop, const KEYPRESS *pKey)
{
	if(pDesktop->pActive)
	{
		WINDOWEVENT Event;
		memset(&Event, 0, sizeof(Event));
		Event.uType = WINDOWEVENT_KEY;
		Event.uWindow = pDesktop->pActive->uId;
		memcpy(&Event.Key, pKey, sizeof(KEYPRESS));
		Post(pDesktop->pActive->uProgramId, &Event);
	}
}

static void InputThread(void *pArgument)
{
	for(;;)
	{
		PS2Controller::WaitForDesktopInput();

		//The front can change while waiting, but not while this runs.
		VCONSOLE *pConsole = Consoles::Front();
		DESKTOP *pDesktop = gDesktops;
		while(pDesktop && pDesktop->pConsole != pConsole)
		{
			pDesktop = pDesktop->pNext;
		}

		MOUSEEVENT MouseEvent;
		while(Mouse->TakeEvent(&MouseEvent))
		{
			if(pDesktop)
			{
				RouteMouse(pDesktop, &MouseEvent);
			}
		}
		KEYPRESS Key;
		while(KBD->TakeKey(&Key))
		{
			if(pDesktop)
			{
				RouteKey(pDesktop, &Key);
			}
		}
	}
}

bool Desktops::Initialize(void)
{
	return Scheduler::CreateThread("Desktops", InputThread, NULL, INPUT_STACK_SIZE) != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The desktop.

bool Desktops::Create(uint uWidth, uint uHeight, uint uColor)
{
	PROCESS *pProcess = CurrentProcess();
	if(pProcess->uDesktop || !Consoles::WaitForFront())
	{
		return false;
	}

	DESKTOP *pDesktop = (DESKTOP *)calloc(1, sizeof(DESKTOP));
	uint *pScreen = (pDesktop && uWidth <= MAX_WINDOW_SIZE && uHeight <= MAX_WINDOW_SIZE) ? (uint *)malloc(uWidth * uHeight * sizeof(uint)) : NULL;
	if(!pScreen)
	{
		if(pDesktop)
		{
			free(pDesktop); //free(NULL) is not allowed in the kernel.
		}
		return false;
	}

	//Its text continues in memory, like in SYS_GRAPHICS_START.
	VCONSOLE *pConsole = Consoles::Current();
	pConsole->Text.Detach();
	if(!Graphics->Start(uWidth, uHeight))
	{
		GRAPHICSMODE Mode;
		if(!Graphics->GetCurrentMode(&Mode))
		{
			pConsole->Text.Attach();
		}
		free(pScreen);
		free(pDesktop);
		return false;
	}
	Consoles::GraphicsStarted(uWidth, uHeight);

	pDesktop->uId = gNextDesktopId++;
	pDesktop->uOwnerId = pProcess->uId;
	pDesktop->pConsole = pConsole;
	pDesktop->uWidth = uWidth;
	pDesktop->uHeight = uHeight;
	pDesktop->uColor = uColor & 0x00FFFFFF;
	pDesktop->iWorkX = 0;
	pDesktop->iWorkY = 0;
	pDesktop->uWorkWidth = uWidth;
	pDesktop->uWorkHeight = uHeight;
	pDesktop->pScreen = pScreen;
	pDesktop->pNext = gDesktops;
	gDesktops = pDesktop;
	pConsole->pDesktop = pDesktop;
	pProcess->uDesktop = pDesktop->uId;

	Compose(pDesktop, 0, 0, uWidth, uHeight);
	if(Mouse->IsPresent())
	{
		Graphics->ShowPointer(true);
	}
	Serial->Log("Desktop %u of %s: %u x %u", pDesktop->uId, pProcess->sPath, uWidth, uHeight);
	return true;
}

bool Desktops::GetInfo(SYSDESKTOPINFO *pOut)
{
	const DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop)
	{
		return false;
	}
	pOut->uWidth = pDesktop->uWidth;
	pOut->uHeight = pDesktop->uHeight;
	pOut->uOwnerId = pDesktop->uOwnerId;
	pOut->iWorkX = pDesktop->iWorkX;
	pOut->iWorkY = pDesktop->iWorkY;
	pOut->uWorkWidth = pDesktop->uWorkWidth;
	pOut->uWorkHeight = pDesktop->uWorkHeight;
	return true;
}

bool Desktops::SetWorkArea(int iX, int iY, uint uWidth, uint uHeight)
{
	DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop || pDesktop->uOwnerId != CurrentProcessId() || iX < 0 || iY < 0 || uWidth == 0 || uHeight == 0
		|| uWidth > pDesktop->uWidth || uHeight > pDesktop->uHeight
		|| (uint)iX > pDesktop->uWidth - uWidth || (uint)iY > pDesktop->uHeight - uHeight)
	{
		return false;
	}
	pDesktop->iWorkX = iX;
	pDesktop->iWorkY = iY;
	pDesktop->uWorkWidth = uWidth;
	pDesktop->uWorkHeight = uHeight;
	return true;
}

uint Desktops::List(SYSWINDOWINFO *pOut, uint uMaxCount)
{
	DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop)
	{
		return 0;
	}

	uint uCount = 0;
	for(KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
	{
		uCount++;
	}

	//The list goes up, the result goes down: the top one is first.
	uint uIndex = uCount;
	for(KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
	{
		uIndex--;
		if(uIndex < uMaxCount)
		{
			SYSWINDOWINFO *pInfo = &pOut[uIndex];
			pInfo->uWindow = pWindow->uId;
			pInfo->uProgramId = pWindow->uProgramId;
			pInfo->iX = pWindow->iX;
			pInfo->iY = pWindow->iY;
			pInfo->uWidth = pWindow->uWidth;
			pInfo->uHeight = pWindow->uHeight;
			pInfo->uFlags = pWindow->uFlags;
			pInfo->uState = pWindow->uState;
			pInfo->bActive = (pDesktop->pActive == pWindow);
			CopyTitle(pInfo->sTitle, pWindow->sTitle);
		}
	}
	return uCount;
}

//Closes a desktop whose owner ended: the programs on it end too, and its console returns to text.
static void CloseDesktop(DESKTOP *pDesktop)
{
	Serial->Log("Desktop %u has closed", pDesktop->uId);
	KillDesktopPrograms(pDesktop->uId);
	while(pDesktop->pBottom)
	{
		KWINDOW *pWindow = pDesktop->pBottom;
		pDesktop->pBottom = pWindow->pAbove;
		free(pWindow->pPixels);
		free(pWindow);
	}
	for(DESKTOP **ppLink = &gDesktops; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pDesktop)
		{
			*ppLink = pDesktop->pNext;
			break;
		}
	}
	pDesktop->pConsole->pDesktop = NULL;
	Consoles::StopGraphics(pDesktop->pConsole);
	free(pDesktop->pScreen);
	free(pDesktop);
}

void Desktops::CloseProgram(uint uProgramId)
{
	if(Mouse->Captor() == uProgramId)
	{
		Mouse->EndCapture();
	}
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		KWINDOW *pWindow = pDesktop->pBottom;
		while(pWindow)
		{
			KWINDOW *pNext = pWindow->pAbove;
			if(pWindow->uProgramId == uProgramId)
			{
				FreeWindow(pWindow);
			}
			pWindow = pNext;
		}
	}

	DESKTOP *pDesktop = gDesktops;
	while(pDesktop && pDesktop->uOwnerId != uProgramId)
	{
		pDesktop = pDesktop->pNext;
	}
	if(pDesktop)
	{
		CloseDesktop(pDesktop);
	}

	//Last, because closing windows tells the owner of the desktop.
	for(EVENTQUEUE **ppLink = &gQueues; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if((*ppLink)->uProgramId == uProgramId)
		{
			EVENTQUEUE *pQueue = *ppLink;
			*ppLink = pQueue->pNext;
			free(pQueue);
			break;
		}
	}
}

uint Desktops::ActiveProgram(VCONSOLE *pConsole)
{
	DESKTOP *pDesktop = pConsole ? pConsole->pDesktop : NULL;
	KWINDOW *pActive = pDesktop ? pDesktop->pActive : NULL;
	return pActive ? pActive->uProgramId : 0;
}

uint Desktops::CurrentConsole(void)
{
	const DESKTOP *pDesktop = CurrentDesktop();
	return pDesktop ? pDesktop->pConsole->uIndex : 0;
}

void Desktops::ConsoleChanged(uint uHostId, uint uProgramId)
{
	WINDOWEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = WINDOWEVENT_CONSOLE;
	Event.uData = uProgramId;
	if(FindProcess(uHostId)) //Else its queue would stay forever.
	{
		Post(uHostId, &Event);
	}
}

void Desktops::ConsoleShown(VCONSOLE *pConsole)
{
	DESKTOP *pDesktop = pConsole->pDesktop;
	if(pDesktop)
	{
		Compose(pDesktop, 0, 0, pDesktop->uWidth, pDesktop->uHeight);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Windows.

uint Desktops::CreateWindow(const WINDOWCREATE *pIn)
{
	DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop || pIn->uWidth == 0 || pIn->uHeight == 0 || pIn->uWidth > MAX_WINDOW_SIZE || pIn->uHeight > MAX_WINDOW_SIZE)
	{
		return 0;
	}

	KWINDOW *pWindow = (KWINDOW *)calloc(1, sizeof(KWINDOW));
	uint *pPixels = pWindow ? (uint *)calloc(pIn->uWidth * pIn->uHeight, sizeof(uint)) : NULL;
	if(!pPixels)
	{
		if(pWindow)
		{
			free(pWindow);
		}
		return 0;
	}

	pWindow->uId = gNextWindowId++;
	pWindow->uProgramId = CurrentProcessId();
	pWindow->pDesktop = pDesktop;
	pWindow->iX = pIn->iX;
	pWindow->iY = pIn->iY;
	pWindow->uWidth = pIn->uWidth;
	pWindow->uHeight = pIn->uHeight;
	pWindow->uFlags = pIn->uFlags & (WINDOW_BOTTOM | WINDOW_TOPMOST | WINDOW_NOTASKBAR | WINDOW_NOACTIVATE);
	pWindow->uState = WINDOWSTATE_HIDDEN;
	pWindow->pPixels = pPixels;
	CopyTitle(pWindow->sTitle, pIn->sTitle);
	LinkOnTop(pWindow);
	NotifyOwner(pDesktop, pWindow->uId);
	return pWindow->uId;
}

bool Desktops::DestroyWindow(uint uWindow)
{
	KWINDOW *pWindow = GetWindow(uWindow, false);
	if(pWindow)
	{
		FreeWindow(pWindow);
	}
	return pWindow != NULL;
}

bool Desktops::SetBounds(uint uWindow, int iX, int iY, uint uWidth, uint uHeight)
{
	KWINDOW *pWindow = GetWindow(uWindow, false);
	if(!pWindow || uWidth == 0 || uHeight == 0 || uWidth > MAX_WINDOW_SIZE || uHeight > MAX_WINDOW_SIZE)
	{
		return false;
	}

	if(uWidth != pWindow->uWidth || uHeight != pWindow->uHeight)
	{
		uint *pPixels = (uint *)calloc(uWidth * uHeight, sizeof(uint));
		if(!pPixels)
		{
			return false;
		}
		const uint uCopyWidth = (uWidth < pWindow->uWidth) ? uWidth : pWindow->uWidth;
		const uint uCopyHeight = (uHeight < pWindow->uHeight) ? uHeight : pWindow->uHeight;
		for(uint uLine = 0; uLine < uCopyHeight; uLine++)
		{
			memcpy(pPixels + uLine * uWidth, pWindow->pPixels + uLine * pWindow->uWidth, uCopyWidth * sizeof(uint));
		}
		free(pWindow->pPixels);
		pWindow->pPixels = pPixels;
	}

	//Where it was, and where it is now.
	const int iOldX = pWindow->iX;
	const int iOldY = pWindow->iY;
	const uint uOldWidth = pWindow->uWidth;
	const uint uOldHeight = pWindow->uHeight;
	pWindow->iX = iX;
	pWindow->iY = iY;
	pWindow->uWidth = uWidth;
	pWindow->uHeight = uHeight;
	if(IsVisible(pWindow))
	{
		Compose(pWindow->pDesktop, iOldX, iOldY, uOldWidth, uOldHeight);
		if(uWidth == uOldWidth && uHeight == uOldHeight)
		{
			ComposeWindow(pWindow);
		}
		//With a new size, the rest is shown when the program draws it: until then the screen keeps what it had there,
		//which looks much better than the black of the new pixels while a window is being resized.
	}
	return true;
}

//For the program of the window, and for others that may change it.
static void ChangeState(KWINDOW *pWindow, uint uState)
{
	if(pWindow->uState == uState)
	{
		return;
	}

	DESKTOP *pDesktop = pWindow->pDesktop;
	const bool bWasVisible = IsVisible(pWindow);
	pWindow->uState = uState;
	if(pWindow->uProgramId != CurrentProcessId())
	{
		PostSimple(pWindow, WINDOWEVENT_STATE, uState); //The owner of the desktop changed it.
	}

	if(IsVisible(pWindow) && !bWasVisible)
	{
		BringToTop(pWindow); //A window that appears is the active one.
	}
	else if(!IsVisible(pWindow) && bWasVisible)
	{
		Forget(pWindow);
		LinkOnTop(pWindow); //Still in the list, it is only hidden.
		ComposeWindow(pWindow);
	}
	else{
		ComposeWindow(pWindow);
	}
	NotifyOwner(pDesktop, pWindow->uId);
}

bool Desktops::SetState(uint uWindow, uint uState)
{
	KWINDOW *pWindow = GetWindow(uWindow, true);
	if(!pWindow || uState > WINDOWSTATE_MAXIMIZED)
	{
		return false;
	}
	ChangeState(pWindow, uState);
	return true;
}

bool Desktops::SetTitle(uint uWindow, const char *sTitle)
{
	KWINDOW *pWindow = GetWindow(uWindow, false);
	if(pWindow)
	{
		CopyTitle(pWindow->sTitle, sTitle);
		NotifyOwner(pWindow->pDesktop, pWindow->uId);
	}
	return pWindow != NULL;
}

bool Desktops::Activate(uint uWindow)
{
	//Any program of the desktop can do this, like the Task Manager.
	KWINDOW *pWindow = FindWindow(uWindow);
	if(!pWindow || pWindow->pDesktop != CurrentDesktop())
	{
		return false;
	}
	if(pWindow->uState == WINDOWSTATE_MINIMIZED)
	{
		ChangeState(pWindow, WINDOWSTATE_NORMAL); //Which also brings it to the top.
		return true;
	}
	if(!IsVisible(pWindow))
	{
		return false;
	}
	BringToTop(pWindow);
	return true;
}

bool Desktops::GetDrawSize(uint uWindow, uint *pWidth, uint *pHeight)
{
	const KWINDOW *pWindow = GetWindow(uWindow, false);
	if(pWindow)
	{
		*pWidth = pWindow->uWidth;
		*pHeight = pWindow->uHeight;
	}
	return pWindow != NULL;
}

bool Desktops::Draw(uint uWindow, const GRAPHICSIMAGE *pImage)
{
	KWINDOW *pWindow = GetWindow(uWindow, false);
	if(!pWindow)
	{
		return false;
	}

	for(uint uLine = pImage->uY; uLine < pImage->uY + pImage->uHeight; uLine++)
	{
		memcpy(pWindow->pPixels + uLine * pWindow->uWidth + pImage->uX, pImage->pPixels + uLine * pWindow->uWidth + pImage->uX,
			pImage->uWidth * sizeof(uint));
	}
	if(IsVisible(pWindow))
	{
		Compose(pWindow->pDesktop, pWindow->iX + pImage->uX, pWindow->iY + pImage->uY, pImage->uWidth, pImage->uHeight);
	}
	return true;
}

bool Desktops::WaitEvent(WINDOWEVENT *pOut, uint uTimeout)
{
	EVENTQUEUE *pQueue = GetQueue(CurrentProcessId(), true);
	if(!pQueue)
	{
		return false;
	}

	const uint uStart = GetTickCount();
	uint uSeen = pQueue->Queue.uGeneration;
	while(pQueue->uCount == 0)
	{
		uint uLeft = WAIT_FOREVER;
		if(uTimeout != WAIT_FOREVER)
		{
			const uint uPassed = GetTickCount() - uStart;
			if(uPassed >= uTimeout)
			{
				return false;
			}
			uLeft = uTimeout - uPassed;
		}
		if(Scheduler::Wait(&pQueue->Queue, uSeen, uLeft, true) == WAKE_KILLED)
		{
			return false;
		}
		uSeen = pQueue->Queue.uGeneration;
	}

	memcpy(pOut, &pQueue->Events[0], sizeof(WINDOWEVENT));
	pQueue->uCount--;
	memmove(&pQueue->Events[0], &pQueue->Events[1], pQueue->uCount * sizeof(WINDOWEVENT));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
