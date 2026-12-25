////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOPS_CPP_
#define _DESKTOPS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktops, see Desktops.h.

    Each desktop has an image of its whole screen (pScreen). Only what can be seen is copied to it, see DrawVisible():
        of each window the parts that no window above it covers, and the background color where there is no window. So
        each pixel is written once, and a window behind others costs next to nothing. What changed is then copied to the
        screen, if the console of the desktop is in front.
    When a window moves, opens or closes, its area is made again (Compose()). When a process draws in its window, only
        the visible parts of that window change (DrawWindow()).
    The process and the kernel share the pixels of a window, see Paging_MapShared(). They belong to the address space of
        the process: when it exits they are freed with it, so only its own calls free them before that.
    The windows of a desktop are in one list from the bottom up, in three layers: WINDOW_BOTTOM, normal, WINDOW_TOPMOST.
    gDisplayLock (see Consoles.h) covers all of it, except the queues of events: those have a KLOCK, because a console tells its host about new text,
        and that has only the lock of the text. A process makes its queue itself, and it goes with the process.
    The input thread waits until the console in front is a desktop and has a key or mouse event, and puts it in the
        queue of the process of the window it is for.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Desktops.h"

#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/Mouse.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INPUT_STACK_SIZE	16384
#define MAX_EVENTS			64		//In the queue of one process. Then the oldest ones are dropped.
#define MAX_WINDOW_SIZE		4096	//Width and height, in pixels.

//Each window above replaces one part by at most four, so this is always enough.
#define PARTS_FOR(uWindows)	((uWindows) * 3 + 1)

#define LAYER_BOTTOM		0
#define LAYER_NORMAL		1
#define LAYER_TOPMOST		2

struct _tag_Desktop;

typedef struct _tag_Kernel_Window {
	uint uId;
	uint uProcessId;
	struct _tag_Desktop *pDesktop;
	int iX;
	int iY;
	uint uWidth;
	uint uHeight;
	uint uFlags;				//WINDOW_*
	uint uState;				//WINDOWSTATE_*
	char sTitle[WINDOW_TITLE_SIZE];
	uint *pPixels;				//uWidth * uHeight, line by line. The process draws in them too, at uProcessPixels.
	uintptr_t uProcessPixels;
	struct _tag_Kernel_Window *pAbove; //The next one up, NULL for the top one.
} KWINDOW;

typedef struct _tag_Desktop {
	uint uId;
	uint uOwnerId;
	VCONSOLE *pConsole;
	uint uWidth;
	uint uHeight;
	uint uOwnWidth;				//What its owner has set. It has another size while a remote user has asked for one.
	uint uOwnHeight;
	uint uBeforeWidth;			//The own size before the last change of it.
	uint uBeforeHeight;
	bool bOwnSize;				//Set while there was a remote user: it counts until that one asks again.
	uint uColor;				//Of the background.
	int iWorkX;					//What maximized windows get, see SYS_DESKTOP_SETWORKAREA.
	int iWorkY;
	uint uWorkWidth;
	uint uWorkHeight;
	uint *pScreen;				//The whole screen, as it can be seen.
	KWINDOW *pBottom;			//All windows, from the bottom up.
	KWINDOW *pActive;			//Gets the keys, NULL if no window can be seen.
	KWINDOW *pCapture;			//Gets the mouse while a button is down.
	KWINDOW *pHover;			//The window under the pointer, for WINDOWEVENT_MOUSELEAVE.
	struct _tag_Desktop *pNext;
} DESKTOP;

typedef struct _tag_Event_Queue {
	uint uProcessId;
	WINDOWEVENT Events[MAX_EVENTS]; //The oldest one first.
	uint uCount;
	WAITQUEUE Queue;			//Woken for every new event.
	struct _tag_Event_Queue *pNext;
} EVENTQUEUE;

//A part of the screen that DrawVisible() still has to look at.
typedef struct _tag_Screen_Part {
	int iLeft;
	int iTop;
	int iRight;					//The first column and line after it.
	int iBottom;
	const KWINDOW *pAbove;		//The windows from this one up may cover it. The ones below it do not.
} SCREENPART;

static SCREENPART *gParts;		//A stack, with space for PARTS_FOR(gWindowCount).
static uint gPartsSize;
static uint gWindowCount;		//On all desktops.

static DESKTOP *gDesktops;
static EVENTQUEUE *gQueues;
static KLOCK gEventLock;		//For gQueues and the events in them.

//What the keyboard asks for all the time, without a lock.
static volatile bool gDesktopInFront;
static volatile uint gFrontProcess;
static uint gNextDesktopId = 1;
static uint gNextWindowId = 1;

//What the user at another system wants, see RemoteScreen.h. 0 if there is none.
static uint gRemoteWidth;
static uint gRemoteHeight;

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

static bool FollowRemote(DESKTOP *pDesktop);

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

//A window that the current process may change: its own, or with bOwner any window of the desktop it owns.
static KWINDOW *GetWindow(uint uId, bool bOwner)
{
	KWINDOW *pWindow = FindWindow(uId);
	if(!pWindow)
	{
		return NULL;
	}
	const uint uProcessId = CurrentProcessId();
	if(pWindow->uProcessId == uProcessId || (bOwner && pWindow->pDesktop->uOwnerId == uProcessId))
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

//With gEventLock. The queue of the current process stays as long as the process.
static EVENTQUEUE *GetQueue(uint uProcessId, bool bCreate)
{
	EVENTQUEUE *pQueue = gQueues;
	while(pQueue && pQueue->uProcessId != uProcessId)
	{
		pQueue = pQueue->pNext;
	}
	if(!pQueue && bCreate)
	{
		pQueue = (EVENTQUEUE *)calloc(1, sizeof(EVENTQUEUE));
		if(pQueue)
		{
			pQueue->uProcessId = uProcessId;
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

//Puts an event in the queue of a process. Movements of the mouse in a row become one event.
static void Post(uint uProcessId, const WINDOWEVENT *pEvent)
{
	const uint uFlags = KLock_Acquire(&gEventLock);
	EVENTQUEUE *pQueue = GetQueue(uProcessId, false);
	if(!pQueue)
	{
		KLock_Release(&gEventLock, uFlags);
		return; //It has ended.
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
	KLock_Release(&gEventLock, uFlags);
}

//Makes the queue of the current process. NULL without memory.
static EVENTQUEUE *OwnQueue(void)
{
	const uint uFlags = KLock_Acquire(&gEventLock);
	EVENTQUEUE *pQueue = GetQueue(CurrentProcessId(), true);
	KLock_Release(&gEventLock, uFlags);
	return pQueue;
}

static void PostSimple(const KWINDOW *pWindow, uint uType, uint uData)
{
	WINDOWEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = uType;
	Event.uWindow = pWindow->uId;
	Event.uData = uData;
	Post(pWindow->uProcessId, &Event);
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

//Copies a part of the image of the desktop to the screen, if the desktop is in front.
static void ShowPart(const DESKTOP *pDesktop, const SCREENPART *pPart)
{
	if(pDesktop->pConsole != Consoles::Front())
	{
		return;
	}
	GRAPHICSIMAGE Image;
	Image.pPixels = pDesktop->pScreen;
	Image.uX = pPart->iLeft;
	Image.uY = pPart->iTop;
	Image.uWidth = pPart->iRight - pPart->iLeft;
	Image.uHeight = pPart->iBottom - pPart->iTop;
	if(Graphics->IsValid(&Image))
	{
		Graphics->Draw(&Image);
	}
}

//Makes the part smaller, so that it is inside the rectangle. False if nothing is left.
static bool Clip(SCREENPART *pPart, int iX, int iY, uint uWidth, uint uHeight)
{
	const int iRight = iX + (int)uWidth;
	const int iBottom = iY + (int)uHeight;
	pPart->iLeft = (pPart->iLeft > iX) ? pPart->iLeft : iX;
	pPart->iTop = (pPart->iTop > iY) ? pPart->iTop : iY;
	pPart->iRight = (pPart->iRight < iRight) ? pPart->iRight : iRight;
	pPart->iBottom = (pPart->iBottom < iBottom) ? pPart->iBottom : iBottom;
	return pPart->iLeft < pPart->iRight && pPart->iTop < pPart->iBottom;
}

//Copies the pixels of the window to the image of the desktop, or the background color if pWindow is NULL.
static void CopyPart(DESKTOP *pDesktop, const KWINDOW *pWindow, const SCREENPART *pPart)
{
	const uint uWidth = pPart->iRight - pPart->iLeft;
	for(int iLine = pPart->iTop; iLine < pPart->iBottom; iLine++)
	{
		uint *pOut = pDesktop->pScreen + iLine * pDesktop->uWidth + pPart->iLeft;
		if(pWindow)
		{
			memcpy(pOut, pWindow->pPixels + (iLine - pWindow->iY) * pWindow->uWidth + (pPart->iLeft - pWindow->iX),
				uWidth * sizeof(uint));
			continue;
		}
		for(uint uPixel = 0; uPixel < uWidth; uPixel++)
		{
			pOut[uPixel] = pDesktop->uColor;
		}
	}
}

//Makes the stack of DrawVisible() large enough for one more window. False without memory.
static bool ReserveParts(void)
{
	const uint uNeeded = PARTS_FOR(gWindowCount + 1);
	if(uNeeded > gPartsSize)
	{
		SCREENPART *pParts = (SCREENPART *)malloc(uNeeded * 2 * sizeof(SCREENPART)); //Not again for every window.
		if(!pParts)
		{
			return false;
		}
		if(gParts)
		{
			free(gParts);
		}
		gParts = pParts;
		gPartsSize = uNeeded * 2;
	}
	return true;
}

static void PushPart(uint *pCount, int iLeft, int iTop, int iRight, int iBottom, const KWINDOW *pAbove)
{
	if(iLeft < iRight && iTop < iBottom)
	{
		SCREENPART *pPart = &gParts[(*pCount)++];
		pPart->iLeft = iLeft;
		pPart->iTop = iTop;
		pPart->iRight = iRight;
		pPart->iBottom = iBottom;
		pPart->pAbove = pAbove;
	}
}

//Draws what can be seen of a window in the area, in the image of the desktop and with bShow also on the screen. With NULL
//	for the window, the background. A part that a window above covers is split into what is left around that window.
static void DrawVisible(DESKTOP *pDesktop, const KWINDOW *pWindow, const SCREENPART *pArea, bool bShow)
{
	SCREENPART Part = *pArea;
	if(pWindow && !Clip(&Part, pWindow->iX, pWindow->iY, pWindow->uWidth, pWindow->uHeight))
	{
		return;
	}

	uint uCount = 0;
	PushPart(&uCount, Part.iLeft, Part.iTop, Part.iRight, Part.iBottom, pWindow ? pWindow->pAbove : pDesktop->pBottom);
	while(uCount > 0)
	{
		Part = gParts[--uCount];
		const KWINDOW *pOver = Part.pAbove;
		SCREENPART Covered = Part;
		while(pOver && !(IsVisible(pOver) && Clip(&Covered, pOver->iX, pOver->iY, pOver->uWidth, pOver->uHeight)))
		{
			Covered = Part;
			pOver = pOver->pAbove;
		}

		if(!pOver)
		{
			CopyPart(pDesktop, pWindow, &Part);
			if(bShow)
			{
				ShowPart(pDesktop, &Part);
			}
			continue;
		}

		//Above it, below it, and what is left of it and right of it between those.
		PushPart(&uCount, Part.iLeft, Part.iTop, Part.iRight, Covered.iTop, pOver->pAbove);
		PushPart(&uCount, Part.iLeft, Covered.iBottom, Part.iRight, Part.iBottom, pOver->pAbove);
		PushPart(&uCount, Part.iLeft, Covered.iTop, Covered.iLeft, Covered.iBottom, pOver->pAbove);
		PushPart(&uCount, Covered.iRight, Covered.iTop, Part.iRight, Covered.iBottom, pOver->pAbove);
	}
}

//Makes a part of the screen again from the background and the windows, and displays it at once.
static void Compose(DESKTOP *pDesktop, int iX, int iY, uint uWidth, uint uHeight)
{
	SCREENPART Area = { 0, 0, (int)pDesktop->uWidth, (int)pDesktop->uHeight, NULL };
	if(!Clip(&Area, iX, iY, uWidth, uHeight))
	{
		return;
	}

	DrawVisible(pDesktop, NULL, &Area, false);
	for(const KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
	{
		if(IsVisible(pWindow))
		{
			DrawVisible(pDesktop, pWindow, &Area, false);
		}
	}
	ShowPart(pDesktop, &Area);
}

//A part of the window changed: draws what can be seen of it. The rest of the screen stays as it is.
static void DrawWindow(KWINDOW *pWindow, uint uX, uint uY, uint uWidth, uint uHeight)
{
	SCREENPART Area = { 0, 0, (int)pWindow->pDesktop->uWidth, (int)pWindow->pDesktop->uHeight, NULL };
	if(IsVisible(pWindow)
		&& Clip(&Area, pWindow->iX + (int)uX, pWindow->iY + (int)uY, uWidth, uHeight))
	{
		DrawVisible(pWindow->pDesktop, pWindow, &Area, true);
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

//For the keyboard: after another window is the active one, or another console is in front.
static void UpdateFront(void)
{
	const DESKTOP *pDesktop = Consoles::Front()->pDesktop;
	gFrontProcess = (pDesktop && pDesktop->pActive) ? pDesktop->pActive->uProcessId : 0;
	gDesktopInFront = (pDesktop != NULL);
}

static void SetActive(DESKTOP *pDesktop, KWINDOW *pWindow)
{
	if(pDesktop->pActive == pWindow)
	{
		return;
	}
	if(pDesktop->pActive)
	{
		if(Mouse->Captor() == pDesktop->pActive->uProcessId)
		{
			Mouse->EndCapture();
		}
		PostSimple(pDesktop->pActive, WINDOWEVENT_DEACTIVATED, 0);
	}
	pDesktop->pActive = pWindow;
	UpdateFront();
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
		UpdateFront();
	}
}

//Memory for the pixels of a window of the current process, black. Returns where the kernel has it, NULL without memory.
static uint *AllocPixels(uint uWidth, uint uHeight, uintptr_t *pProcessPixels)
{
	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	const uint uBytes = uWidth * uHeight * sizeof(uint);
	uint *pPixels = (uint *)Paging_MapShared(pProcess->pDirectory, uBytes, pProcessPixels);
	pProcess->uWindowBytes += pPixels ? uBytes : 0;
	return pPixels;
}

static void FreePixels(uintptr_t uProcessPixels, uint uWidth, uint uHeight)
{
	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	const uint uBytes = uWidth * uHeight * sizeof(uint);
	Paging_UnmapShared(pProcess->pDirectory, uProcessPixels, uBytes);
	pProcess->uWindowBytes -= uBytes;
}

//Its pixels are not freed, see the top of this file.
static void FreeWindow(KWINDOW *pWindow)
{
	DESKTOP *pDesktop = pWindow->pDesktop;
	const uint uId = pWindow->uId;
	Forget(pWindow);
	ComposeWindow(pWindow);
	free(pWindow);
	gWindowCount--;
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
	Post(pTarget->uProcessId, &Event);

	if(pMouse->uButtons == 0)
	{
		pDesktop->pCapture = NULL;
	}
}

//For the active window, except the Windows key: that is for the owner of the desktop.
static void RouteKey(DESKTOP *pDesktop, const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_LWIN)
	{
		WINDOWEVENT Event;
		memset(&Event, 0, sizeof(Event));
		Event.uType = WINDOWEVENT_MENUKEY;
		Post(pDesktop->uOwnerId, &Event);
		return;
	}
	if(pDesktop->pActive)
	{
		WINDOWEVENT Event;
		memset(&Event, 0, sizeof(Event));
		Event.uType = WINDOWEVENT_KEY;
		Event.uWindow = pDesktop->pActive->uId;
		memcpy(&Event.Key, pKey, sizeof(KEYPRESS));
		Post(pDesktop->pActive->uProcessId, &Event);
	}
}

static void InputThread(void *pArgument)
{
	(void)Bkl::ReleaseAll(); //gDisplayLock is enough.
	for(;;)
	{
		PS2Controller::WaitForDesktopInput();

		//The front can change while waiting, but not while this runs. If it is not a desktop anymore, the input is not for this thread.
		MutexGuard Guard(&gDisplayLock);
		if(!gDesktopInFront)
		{
			continue;
		}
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

bool Desktops::Initialize()
{
	KLock_Init(&gEventLock, "events", LOCK_RANK_EVENTS);
	return Scheduler::CreateThread("Desktops", InputThread, NULL, INPUT_STACK_SIZE) != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The desktop.

//For the console of the process, which is in front and has no desktop.
static bool CreateDesktop(PROCESS *pProcess, uint uWidth, uint uHeight, uint uColor)
{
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
	pDesktop->uOwnWidth = uWidth;
	pDesktop->uOwnHeight = uHeight;
	pDesktop->uBeforeWidth = uWidth;
	pDesktop->uBeforeHeight = uHeight;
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
	UpdateFront();

	Compose(pDesktop, 0, 0, uWidth, uHeight);
	if(Mouse->IsPresent())
	{
		Graphics->ShowPointer(true);
	}
	Serial->Log("Desktop %u of %s: %u x %u", pDesktop->uId, pProcess->sPath, uWidth, uHeight);
	return true;
}

void Desktops::MouseArrived(void)
{
	MutexGuard Guard(&gDisplayLock);
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		pDesktop->pConsole->bPointer = true;
		if(pDesktop->pConsole == Consoles::Front())
		{
			Graphics->ShowPointer(true);
		}
	}
}

bool Desktops::Create(uint uWidth, uint uHeight, uint uColor)
{
	PROCESS *pProcess = CurrentProcess();
	if(!Consoles::CanUseGraphics() || !Consoles::LockFront())
	{
		return false;
	}
	const bool bResult = !pProcess->uDesktop && ReserveParts() && OwnQueue() && CreateDesktop(pProcess, uWidth, uHeight, uColor);
	if(bResult)
	{
		(void)FollowRemote(CurrentDesktop());
	}
	Scheduler::Unlock(&gDisplayLock);
	return bResult;
}

bool Desktops::GetInfo(SYSDESKTOPINFO *pOut)
{
	MutexGuard Guard(&gDisplayLock);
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

//The desktop in front, or else the first one.
bool Desktops::Join(bool bJoin)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pFound = gDesktops;
	for(const DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		pFound = (pDesktop->pConsole == Consoles::Front()) ? pDesktop : pFound;
	}
	PROCESS *pProcess = CurrentProcess();
	if(bJoin && pFound && !pProcess->uDesktop)
	{
		pProcess->uDesktop = pFound->uId;
	}
	return pFound != NULL;
}

bool Desktops::SetWorkArea(int iX, int iY, uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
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

//Does the screen have this size?
static bool HasMode(uint uWidth, uint uHeight)
{
	GRAPHICSMODE Mode;
	for(uint uIndex = 0; Graphics->GetMode(uIndex, &Mode); uIndex++)
	{
		if(Mode.uWidth == uWidth && Mode.uHeight == uHeight)
		{
			return true;
		}
	}
	return false;
}

//Gives the screen the size, for a desktop in front. When that fails it gets the one of the desktop back, and if that fails too, text mode.
static bool SetScreenSize(DESKTOP *pDesktop, uint uWidth, uint uHeight)
{
	const bool bPointer = Graphics->IsPointerShown();
	Mouse->EndCapture();
	const bool bStarted = Graphics->StartAny(uWidth, uHeight);
	if(!bStarted && !Graphics->StartAny(pDesktop->uWidth, pDesktop->uHeight))
	{
		pDesktop->pConsole->uGraphicsWidth = 0;
		pDesktop->pConsole->Text.Attach();
		return false;
	}
	if(!bStarted)
	{
		Compose(pDesktop, 0, 0, pDesktop->uWidth, pDesktop->uHeight);
	}
	Graphics->ShowPointer(bPointer);
	return bStarted;
}

//To any size. False if it keeps the one that it had.
static bool ChangeSize(DESKTOP *pDesktop, uint uWidth, uint uHeight)
{
	if(uWidth == pDesktop->uWidth && uHeight == pDesktop->uHeight)
	{
		return true;
	}
	uint *pScreen = (uint *)malloc(uWidth * uHeight * sizeof(uint));
	if(!pScreen)
	{
		return false;
	}
	//In the background, the screen gets the size when the desktop comes to the front.
	if(pDesktop->pConsole == Consoles::Front() && !SetScreenSize(pDesktop, uWidth, uHeight))
	{
		free(pScreen);
		return false;
	}
	pDesktop->pConsole->uGraphicsWidth = uWidth;
	pDesktop->pConsole->uGraphicsHeight = uHeight;

	//What the work area leaves out, like a taskbar, stays as wide and as high.
	const uint uOutsideX = pDesktop->uWidth - pDesktop->uWorkWidth;
	const uint uOutsideY = pDesktop->uHeight - pDesktop->uWorkHeight;
	if(uOutsideX < uWidth && uOutsideY < uHeight)
	{
		pDesktop->uWorkWidth = uWidth - uOutsideX;
		pDesktop->uWorkHeight = uHeight - uOutsideY;
	}
	else{
		pDesktop->iWorkX = 0;
		pDesktop->iWorkY = 0;
		pDesktop->uWorkWidth = uWidth;
		pDesktop->uWorkHeight = uHeight;
	}

	free(pDesktop->pScreen);
	pDesktop->pScreen = pScreen;
	pDesktop->uWidth = uWidth;
	pDesktop->uHeight = uHeight;
	Compose(pDesktop, 0, 0, uWidth, uHeight);
	for(const KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
	{
		PostSimple(pWindow, WINDOWEVENT_SCREENSIZE, 0);
	}
	Serial->Log("Desktop %u: %u x %u", pDesktop->uId, uWidth, uHeight);
	return true;
}

//The size that the remote user wants, or the own one again when there is none any more.
static bool FollowRemote(DESKTOP *pDesktop)
{
	const bool bRemote = gRemoteWidth && !pDesktop->bOwnSize;
	return ChangeSize(pDesktop, bRemote ? gRemoteWidth : pDesktop->uOwnWidth, bRemote ? gRemoteHeight : pDesktop->uOwnHeight);
}

bool Desktops::SetSize(uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop || pDesktop->uOwnerId != CurrentProcessId())
	{
		return false;
	}
	if(gRemoteWidth && uWidth == gRemoteWidth && uHeight == gRemoteHeight)
	{
		//Back to it, after another size was tried.
		if(pDesktop->bOwnSize)
		{
			pDesktop->uOwnWidth = pDesktop->uBeforeWidth;
			pDesktop->uOwnHeight = pDesktop->uBeforeHeight;
			pDesktop->bOwnSize = false;
		}
		return FollowRemote(pDesktop);
	}
	if(uWidth > MAX_WINDOW_SIZE || uHeight > MAX_WINDOW_SIZE || !HasMode(uWidth, uHeight) || !ChangeSize(pDesktop, uWidth, uHeight))
	{
		return false;
	}
	pDesktop->uBeforeWidth = pDesktop->uOwnWidth;
	pDesktop->uBeforeHeight = pDesktop->uOwnHeight;
	pDesktop->uOwnWidth = uWidth;
	pDesktop->uOwnHeight = uHeight;
	pDesktop->bOwnSize = gRemoteWidth != 0;
	return true;
}

//The desktop in front follows at once, the others when they come to the front.
void Desktops::SetRemoteSize(uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	gRemoteWidth = uWidth;
	gRemoteHeight = uHeight;
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		pDesktop->bOwnSize = false;
	}
	if(Consoles::Front()->pDesktop)
	{
		(void)FollowRemote(Consoles::Front()->pDesktop);
	}
}

//A process gets one event, for its lowest window: it has the same preferences in all of them.
bool Desktops::PreferencesChanged(void)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop)
	{
		return false;
	}
	for(const KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
	{
		const KWINDOW *pFirst = pDesktop->pBottom;
		while(pFirst->uProcessId != pWindow->uProcessId)
		{
			pFirst = pFirst->pAbove;
		}
		if(pFirst == pWindow)
		{
			PostSimple(pWindow, WINDOWEVENT_PREFERENCES, 0);
		}
	}
	return true;
}

uint Desktops::List(SYSWINDOWINFO *pOut, uint uMaxCount)
{
	MutexGuard Guard(&gDisplayLock);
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
			pInfo->uProcessId = pWindow->uProcessId;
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

//Closes a desktop whose owner exited: the processes on it end too, and its console returns to text.
static void CloseDesktop(DESKTOP *pDesktop)
{
	Serial->Log("Desktop %u has closed", pDesktop->uId);
	KillDesktopProcesses(pDesktop->uId);
	while(pDesktop->pBottom)
	{
		KWINDOW *pWindow = pDesktop->pBottom;
		pDesktop->pBottom = pWindow->pAbove;
		free(pWindow); //The processes still run, their pixels are freed with them.
		gWindowCount--;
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
	UpdateFront();
	Consoles::StopGraphics(pDesktop->pConsole);
	free(pDesktop->pScreen);
	free(pDesktop);
}

void Desktops::CloseProcess(uint uProcessId)
{
	MutexGuard Guard(&gDisplayLock);
	if(Mouse->Captor() == uProcessId)
	{
		Mouse->EndCapture();
	}
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		KWINDOW *pWindow = pDesktop->pBottom;
		while(pWindow)
		{
			KWINDOW *pNext = pWindow->pAbove;
			if(pWindow->uProcessId == uProcessId)
			{
				FreeWindow(pWindow);
			}
			pWindow = pNext;
		}
	}

	DESKTOP *pDesktop = gDesktops;
	while(pDesktop && pDesktop->uOwnerId != uProcessId)
	{
		pDesktop = pDesktop->pNext;
	}
	if(pDesktop)
	{
		CloseDesktop(pDesktop);
	}

	//Last, because closing windows tells the owner of the desktop.
	const uint uFlags = KLock_Acquire(&gEventLock);
	for(EVENTQUEUE **ppLink = &gQueues; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if((*ppLink)->uProcessId == uProcessId)
		{
			EVENTQUEUE *pQueue = *ppLink;
			*ppLink = pQueue->pNext;
			free(pQueue);
			break;
		}
	}
	KLock_Release(&gEventLock, uFlags);
}

uint Desktops::ActiveProcess(VCONSOLE *pConsole)
{
	DESKTOP *pDesktop = pConsole ? pConsole->pDesktop : NULL;
	KWINDOW *pActive = pDesktop ? pDesktop->pActive : NULL;
	return pActive ? pActive->uProcessId : 0;
}

uint Desktops::CurrentConsole(void)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pDesktop = CurrentDesktop();
	return pDesktop ? pDesktop->pConsole->uIndex : 0;
}

void Desktops::ConsoleChanged(uint uHostId, uint uProcessId)
{
	WINDOWEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = WINDOWEVENT_CONSOLE;
	Event.uData = uProcessId;
	Post(uHostId, &Event);
}

void Desktops::FrontChanged(void)
{
	UpdateFront();
}

bool Desktops::IsFront(void)
{
	return gDesktopInFront;
}

uint Desktops::FrontProcess(void)
{
	return gFrontProcess;
}

void Desktops::NeedEvents(void)
{
	(void)OwnQueue();
}

void Desktops::AskToClose(void)
{
	MutexGuard Guard(&gDisplayLock);
	for(const DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		for(const KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
		{
			if(pWindow->uProcessId != pDesktop->uOwnerId)
			{
				PostSimple(pWindow, WINDOWEVENT_CLOSE, 0);
			}
		}
	}
}

bool Desktops::HasProcessWindows(void)
{
	MutexGuard Guard(&gDisplayLock);
	for(const DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		for(const KWINDOW *pWindow = pDesktop->pBottom; pWindow; pWindow = pWindow->pAbove)
		{
			if(pWindow->uProcessId != pDesktop->uOwnerId)
			{
				return true;
			}
		}
	}
	return false;
}

void Desktops::ConsoleShown(VCONSOLE *pConsole)
{
	MutexGuard Guard(&gDisplayLock);
	DESKTOP *pDesktop = pConsole->pDesktop;
	if(pDesktop)
	{
		Compose(pDesktop, 0, 0, pDesktop->uWidth, pDesktop->uHeight);
		(void)FollowRemote(pDesktop);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Windows.

uint Desktops::CreateWindow(const WINDOWCREATE *pIn)
{
	MutexGuard Guard(&gDisplayLock);
	DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop || pIn->uWidth == 0 || pIn->uHeight == 0 || pIn->uWidth > MAX_WINDOW_SIZE || pIn->uHeight > MAX_WINDOW_SIZE
		|| !ReserveParts() || !OwnQueue())
	{
		return 0;
	}

	KWINDOW *pWindow = (KWINDOW *)calloc(1, sizeof(KWINDOW));
	uintptr_t uProcessPixels = 0;
	uint *pPixels = pWindow ? AllocPixels(pIn->uWidth, pIn->uHeight, &uProcessPixels) : NULL;
	if(!pPixels)
	{
		if(pWindow)
		{
			free(pWindow);
		}
		return 0;
	}

	gWindowCount++;
	pWindow->uId = gNextWindowId++;
	pWindow->uProcessId = CurrentProcessId();
	pWindow->pDesktop = pDesktop;
	pWindow->iX = pIn->iX;
	pWindow->iY = pIn->iY;
	pWindow->uWidth = pIn->uWidth;
	pWindow->uHeight = pIn->uHeight;
	pWindow->uFlags = pIn->uFlags & (WINDOW_BOTTOM | WINDOW_TOPMOST | WINDOW_NOTASKBAR | WINDOW_NOACTIVATE);
	pWindow->uState = WINDOWSTATE_HIDDEN;
	pWindow->pPixels = pPixels;
	pWindow->uProcessPixels = uProcessPixels;
	CopyTitle(pWindow->sTitle, pIn->sTitle);
	LinkOnTop(pWindow);
	NotifyOwner(pDesktop, pWindow->uId);
	return pWindow->uId;
}

bool Desktops::DestroyWindow(uint uWindow)
{
	MutexGuard Guard(&gDisplayLock);
	KWINDOW *pWindow = GetWindow(uWindow, false);
	if(!pWindow)
	{
		return false;
	}
	const uintptr_t uProcessPixels = pWindow->uProcessPixels;
	const uint uWidth = pWindow->uWidth;
	const uint uHeight = pWindow->uHeight;
	FreeWindow(pWindow);
	FreePixels(uProcessPixels, uWidth, uHeight);
	return true;
}

bool Desktops::SetBounds(uint uWindow, int iX, int iY, uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	KWINDOW *pWindow = GetWindow(uWindow, false);
	if(!pWindow || uWidth == 0 || uHeight == 0 || uWidth > MAX_WINDOW_SIZE || uHeight > MAX_WINDOW_SIZE)
	{
		return false;
	}

	if(uWidth != pWindow->uWidth || uHeight != pWindow->uHeight)
	{
		uintptr_t uProcessPixels = 0;
		uint *pPixels = AllocPixels(uWidth, uHeight, &uProcessPixels);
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
		FreePixels(pWindow->uProcessPixels, pWindow->uWidth, pWindow->uHeight);
		pWindow->pPixels = pPixels;
		pWindow->uProcessPixels = uProcessPixels;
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
		//With a new size, the rest is displayed when the process draws it: until then the screen keeps what it had there,
		//which looks much better than the black of the new pixels while a window is being resized.
	}
	return true;
}

//For the process of the window, and for others that may change it.
static void ChangeState(KWINDOW *pWindow, uint uState)
{
	if(pWindow->uState == uState)
	{
		return;
	}

	DESKTOP *pDesktop = pWindow->pDesktop;
	const bool bWasVisible = IsVisible(pWindow);
	pWindow->uState = uState;
	if(pWindow->uProcessId != CurrentProcessId())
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
	MutexGuard Guard(&gDisplayLock);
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
	MutexGuard Guard(&gDisplayLock);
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
	MutexGuard Guard(&gDisplayLock);
	//Any process of the desktop can do this, like the Task Manager.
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

uintptr_t Desktops::GetPixels(uint uWindow)
{
	MutexGuard Guard(&gDisplayLock);
	const KWINDOW *pWindow = GetWindow(uWindow, false);
	return pWindow ? pWindow->uProcessPixels : 0;
}

bool Desktops::Draw(uint uWindow, uint uX, uint uY, uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	KWINDOW *pWindow = GetWindow(uWindow, false);
	if(!pWindow || uX > pWindow->uWidth || uWidth > pWindow->uWidth - uX || uY > pWindow->uHeight || uHeight > pWindow->uHeight - uY)
	{
		return false;
	}
	DrawWindow(pWindow, uX, uY, uWidth, uHeight);
	return true;
}

//Takes the oldest event out of the queue. False if it is empty.
static bool TakeEvent(EVENTQUEUE *pQueue, WINDOWEVENT *pOut)
{
	const uint uFlags = KLock_Acquire(&gEventLock);
	const bool bEvent = pQueue->uCount > 0;
	if(bEvent)
	{
		memcpy(pOut, &pQueue->Events[0], sizeof(WINDOWEVENT));
		pQueue->uCount--;
		memmove(&pQueue->Events[0], &pQueue->Events[1], pQueue->uCount * sizeof(WINDOWEVENT));
	}
	KLock_Release(&gEventLock, uFlags);
	return bEvent;
}

bool Desktops::WaitEvent(WINDOWEVENT *pOut, uint uTimeout)
{
	EVENTQUEUE *pQueue = OwnQueue();
	if(!pQueue)
	{
		return false;
	}

	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uSeen = pQueue->Queue.uGeneration;
		WINDOWEVENT Event; //The memory of the process must not be used with a KLOCK, it can cause a page fault.
		if(TakeEvent(pQueue, &Event))
		{
			memcpy(pOut, &Event, sizeof(WINDOWEVENT));
			return true;
		}
		const uint uPassed = GetTickCount() - uStart;
		if(uTimeout != WAIT_FOREVER && uPassed >= uTimeout)
		{
			return false;
		}
		if(Scheduler::Wait(&pQueue->Queue, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uPassed, true) == WAKE_KILLED)
		{
			return false;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
