////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_APPLICATION_CPP_
#define _FORMS_APPLICATION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Application.h: the loop that draws, waits for events and runs the timers.
    The lists are plain pointers, because a process runs no constructors of globals.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "Application.h"
#include "Form.h"
#include "Timer.h"
#include "Menu.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_TIMER_TICKS		64		//Ticks in one go, so that timers can not keep the events away.
#define MAX_EVENTS_FIRST	16		//Events in a row before the timers get a turn, so that events can not keep them away either.

static Form *gForms;
static Timer *gTimers;
static uint gTimerRound;	//Counts the calls of RunTimers().
static uint gEventsInRow;		//Handled since the timers had their turn.
static ContextMenu *gOpenMenu;
static Form *gOpenMenuOwner;
static Form *gPopupOwner;
static bool gExit;
static bool gExitOnCtrlC;
static bool gInitialized;
static bool gToldNoDesktop;		//The message is displayed once.
static int gDesktopWidth;
static int gDesktopHeight;
static Preferences *gPreferences;	//NULL until Prefs().


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The largest mode that fits in this size, and has fewer pixels than uBelow. False if there is none.
static bool FindMode(uint uWidth, uint uHeight, uint uBelow, GRAPHICSMODE *pOut)
{
	GRAPHICSMODE Mode;
	uint uPixels = 0;
	for(uint uIndex = 0; Graphics::GetMode(uIndex, &Mode); uIndex++)
	{
		const uint uModePixels = Mode.uWidth * Mode.uHeight;
		if(Mode.uWidth <= uWidth && Mode.uHeight <= uHeight && uModePixels > uPixels && uModePixels < uBelow)
		{
			uPixels = uModePixels;
			memcpy(pOut, &Mode, sizeof(Mode));
		}
	}
	return uPixels != 0;
}

bool Application::CreateDesktop(uint uColor, uint uWidth, uint uHeight)
{
	SYSDESKTOPINFO Info;
	if(Desktop::GetInfo(&Info))
	{
		return false; //On one already.
	}

	//When there is not enough memory for one, a smaller one can still work.
	GRAPHICSMODE Mode;
	uint uBelow = 0xFFFFFFFF;
	while(FindMode(uWidth, uHeight, uBelow, &Mode))
	{
		if(Desktop::Create(Mode.uWidth, Mode.uHeight, uColor))
		{
			return Initialize();
		}
		uBelow = Mode.uWidth * Mode.uHeight;
	}
	printf("There is no graphics mode for a desktop.\n");
	return false;
}

bool Application::Initialize(void)
{
	if(gInitialized)
	{
		return true;
	}

	SYSDESKTOPINFO Info;
	if(!Desktop::GetInfo(&Info) && !(Desktop::Join() && Desktop::GetInfo(&Info))) //Started from outside of it.
	{
		if(!gToldNoDesktop)
		{
			printf("This application runs on Desktop: type desktop, then start it with Task, Run...\n");
			gToldNoDesktop = true;
		}
		return false;
	}
	if(!Painter::LoadFont())
	{
		printf("The font could not be loaded.\n");
		return false;
	}
	Theme::Refresh(Prefs());
	gDesktopWidth = Info.uWidth;
	gDesktopHeight = Info.uHeight;
	Keyboard::KillCommand(false);
	gInitialized = true;
	return true;
}

Preferences *Application::Prefs(void)
{
	if(!gPreferences)
	{
		gPreferences = new Preferences();
	}
	return gPreferences;
}

bool Application::RefreshPrefs(bool bAlways)
{
	const bool bPrefs = Prefs()->Refresh(bAlways);
	const bool bColors = Theme::Refresh(Prefs(), bAlways);
	if(Painter::UpdateTextFont())
	{
		ApplicationLoop::FontChanged();
	}
	else if(bPrefs || bColors)
	{
		ApplicationLoop::InvalidateAll();
	}
	return bPrefs || bColors;
}

int Application::DesktopWidth(void)
{
	return gDesktopWidth;
}

int Application::DesktopHeight(void)
{
	return gDesktopHeight;
}

Rect Application::WorkArea(void)
{
	SYSDESKTOPINFO Info;
	if(!Desktop::GetInfo(&Info))
	{
		return Rect(0, 0, gDesktopWidth, gDesktopHeight);
	}
	return Rect(Info.iWorkX, Info.iWorkY, Info.uWorkWidth, Info.uWorkHeight);
}

int Application::Run(Form *pMainForm)
{
	return ApplicationLoop::Run(pMainForm);
}

int Application::Run(void)
{
	return ApplicationLoop::Run(NULL);
}

void Application::Exit(void)
{
	gExit = true;
}

void Application::SetExitOnCtrlC(bool bExit)
{
	gExitOnCtrlC = bExit;
}

void Application::Update(void)
{
	ApplicationLoop::PaintAll();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int ApplicationLoop::Run(Form *pMainForm)
{
	if(pMainForm ? !pMainForm->Show() : !Application::Initialize())
	{
		return 1;
	}
	gExit = false;
	for(;;)
	{
		if(gExit)
		{
			gExit = false;
			return 0;
		}

		bool bOpen = false;
		for(Form *pForm = gForms; pForm && !bOpen; pForm = pForm->pNextForm)
		{
			bOpen = pMainForm ? (pForm == pMainForm && pForm->IsOpen()) : pForm->IsOpen();
		}
		if(!bOpen)
		{
			return 0;
		}
		if(!HandleOne())
		{
			return 1;
		}
	}
}

void ApplicationLoop::PaintAll(void)
{
	for(Form *pForm = gForms; pForm; pForm = pForm->pNextForm)
	{
		pForm->Paint();
	}
}

//The text of every form has another size now.
void ApplicationLoop::FontChanged(void)
{
	ContextMenu::CloseAll(); //It was measured with the old font.
	for(Form *pForm = gForms; pForm; pForm = pForm->pNextForm)
	{
		pForm->FontChanged();
	}
}

void ApplicationLoop::InvalidateAll(void)
{
	for(Form *pForm = gForms; pForm; pForm = pForm->pNextForm)
	{
		pForm->Invalidate();
	}
}

//Runs the timers and handles one event. Events that wait already go before the timers: a game that needs longer for a frame than the time
//	between two frames has a timer that is always due, and would handle one key or one move of the mouse for each frame.
bool ApplicationLoop::HandleOne(void)
{
	const bool bEventsFirst = gEventsInRow > 0 && gEventsInRow < MAX_EVENTS_FIRST;
	if(!bEventsFirst)
	{
		gEventsInRow = 0;
		RunTimers();
	}
	PaintAll();

	WINDOWEVENT Event;
	if(!Desktop::WaitEvent(&Event, bEventsFirst ? 0 : TimeToNextTimer()))
	{
		gEventsInRow = 0;
		if(Keyboard::KillCommand() && !gExitOnCtrlC)
		{
			//The kernel does not send CTRL+C as a key: the active form gets it as one, for Copy.
			Keyboard::KillCommand(false);
			for(Form *pForm = gForms; pForm; pForm = pForm->pNextForm)
			{
				if(pForm->IsOpen() && pForm->IsActive())
				{
					memset(&Event, 0, sizeof(Event));
					Event.uType = WINDOWEVENT_KEY;
					Event.uWindow = pForm->Win.Handle();
					Event.Key.uKey = KEY_C;
					Event.Key.uModifiers = KEYMOD_CTRL;
					Event.Key.cCharacter = 0;
					pForm->HandleEvent(&Event);
					break;
				}
			}
			return true;
		}
		return !Keyboard::KillCommand(); //Else the time was up, for a timer.
	}
	gEventsInRow++;
	if(Event.uType == WINDOWEVENT_ACTIVATED)
	{
		Application::RefreshPrefs();
	}
	if(Event.uType == WINDOWEVENT_PREFERENCES)
	{
		Application::RefreshPrefs(true);
		return true;
	}
	if(Event.uType == WINDOWEVENT_DESKTOP)
	{
		for(Form *pForm = gForms; pForm; pForm = pForm->pNextForm)
		{
			if(pForm->IsOpen())
			{
				pForm->OnDesktopChanged(Event.uWindow);
			}
		}
		return true;
	}
	if(Event.uType == WINDOWEVENT_MENUKEY)
	{
		for(Form *pForm = gForms; pForm; pForm = pForm->pNextForm)
		{
			if(pForm->IsOpen() && !(pForm->pModal && pForm->pModal->IsOpen())) //A dialog has to be answered first.
			{
				pForm->OnMenuKey();
			}
		}
		return true;
	}
	if(Event.uType == WINDOWEVENT_CONSOLE)
	{
		for(Form *pForm = gForms; pForm; pForm = pForm->pNextForm)
		{
			if(pForm->IsOpen())
			{
				pForm->OnConsoleChanged(Event.uData);
			}
		}
		return true;
	}
	SYSDESKTOPINFO Info;
	if(Event.uType == WINDOWEVENT_SCREENSIZE && Desktop::GetInfo(&Info))
	{
		gDesktopWidth = Info.uWidth;
		gDesktopHeight = Info.uHeight;
		ContextMenu::CloseAll(); //It was placed for the old size.
	}
	for(Form *pForm = gForms; pForm; pForm = pForm->pNextForm)
	{
		if(pForm->IsOpen() && pForm->Win.Handle() == Event.uWindow)
		{
			pForm->HandleEvent(&Event);
			break;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ApplicationLoop::AddForm(Form *pForm)
{
	Form **ppLast = &gForms;
	while(*ppLast)
	{
		ppLast = &(*ppLast)->pNextForm;
	}
	*ppLast = pForm;
	pForm->pNextForm = NULL;
}

void ApplicationLoop::RemoveForm(Form *pForm)
{
	if(gOpenMenuOwner == pForm)
	{
		ContextMenu::CloseAll();
	}
	if(gPopupOwner == pForm)
	{
		gPopupOwner = NULL;
	}
	for(Form **ppForm = &gForms; *ppForm; ppForm = &(*ppForm)->pNextForm)
	{
		if(*ppForm == pForm)
		{
			*ppForm = pForm->pNextForm;
			break;
		}
	}
}

//Down and to the right of the last one, also of other applications: by the number of windows on the desktop.
void ApplicationLoop::NextPlace(int *pX, int *pY)
{
	SYSWINDOWINFO Info;
	const uint uPlace = Desktop::List(&Info, 1);
	*pX = 40 + (uPlace % 8) * 30;
	*pY = 30 + (uPlace % 8) * 30;
}

void ApplicationLoop::SetOpenMenu(ContextMenu *pMenu, Form *pOwner)
{
	gOpenMenu = pMenu;
	gOpenMenuOwner = pMenu ? pOwner : NULL;
}

ContextMenu *ApplicationLoop::OpenMenu(void)
{
	return gOpenMenu;
}

Form *ApplicationLoop::OpenMenuOwner(void)
{
	return gOpenMenuOwner;
}

void ApplicationLoop::SetPopupOwner(Form *pOwner)
{
	Form *pOld = gPopupOwner;
	gPopupOwner = pOwner;
	if(pOld && pOld != pOwner)
	{
		pOld->Invalidate(); //The title and the focus are drawn as they are now.
	}
	if(pOwner)
	{
		pOwner->Invalidate();
	}
}

Form *ApplicationLoop::PopupOwner(void)
{
	return gPopupOwner;
}

bool ApplicationLoop::IsExiting(void)
{
	return gExit;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ApplicationLoop::AddTimer(Timer *pTimer)
{
	pTimer->pNext = gTimers;
	gTimers = pTimer;
}

void ApplicationLoop::RemoveTimer(Timer *pTimer)
{
	for(Timer **ppTimer = &gTimers; *ppTimer; ppTimer = &(*ppTimer)->pNext)
	{
		if(*ppTimer == pTimer)
		{
			*ppTimer = pTimer->pNext;
			break;
		}
	}
}

void ApplicationLoop::RunTimers(void)
{
	const uint uNow = GetTickCount();
	gTimerRound++;
	//One at a time, from the start of the list again: a Tick can stop or destroy any timer.
	for(int iTick = 0; iTick < MAX_TIMER_TICKS; iTick++)
	{
		Timer *pDue = NULL;
		for(Timer *pTimer = gTimers; pTimer && !pDue; pTimer = pTimer->pNext)
		{
			pDue = (pTimer->uRound != gTimerRound && (int)(uNow - pTimer->uDue) >= 0) ? pTimer : NULL;
		}
		if(!pDue)
		{
			break;
		}
		pDue->uRound = gTimerRound; //Each timer once in a call, so that one with an interval of 0 is not again before the windows are painted.
		pDue->uDue = uNow + pDue->uInterval;
		pDue->Tick.Raise(pDue);
	}
}

uint ApplicationLoop::TimeToNextTimer(void)
{
	if(!gTimers)
	{
		return WAIT_FOREVER;
	}
	const uint uNow = GetTickCount();
	uint uWait = WAIT_FOREVER;
	for(Timer *pTimer = gTimers; pTimer; pTimer = pTimer->pNext)
	{
		const int iLeft = (int)(pTimer->uDue - uNow);
		const uint uLeft = (iLeft > 0) ? (uint)iLeft : 0;
		uWait = (uLeft < uWait) ? uLeft : uWait;
	}
	return uWait;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
