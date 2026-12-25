////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_TASKBAR_CPP_
#define _DESKTOP_TASKBAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The taskbar of Desktop, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Imaging/Icons.h"
#include "Desktop.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BUTTON_TOP			4
#define BUTTON_HEIGHT		(TASKBAR_HEIGHT - 2 * BUTTON_TOP)
#define TASK_WIDTH			40
#define TASK_ICON			"Taskbar\\TaskButton"	//In System\Icons, see Icons::Get().
#define TASKBAR_ICON_SIZE	24
#define SHORTCUT_WIDTH		32
#define MENU_INTERVAL		2000	//Milliseconds between looks at the files of the menu.
#define CLOCK_WIDTH			80		//Wider if the format of the time needs it.
#define CLOCK_MARGIN		8
#define BUTTON_PADDING		10		//At the left and the right of the title.
#define MAX_BUTTON_WIDTH	180		//Longer titles are cut off.
#define MIN_BUTTON_WIDTH	24
#define GAP					4
#define MAX_WINDOWS			64		//That the taskbar looks at.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

IconButton::IconButton(void)
{
	this->pIcon = NULL;
	this->SetTabStop(false);
}

void IconButton::SetIcon(const Image *pIcon)
{
	this->pIcon = pIcon;
	this->Invalidate();
}

void IconButton::OnMouseDown(const MOUSEEVENT *pMouse)
{
	Button::OnMouseDown(pMouse);
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->Press.Raise(this);
	}
}

void IconButton::PaintBack(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight,
		this->IsPressed() ? COLOR_TASKBAR_PRESSED : this->IsMouseOver() ? COLOR_TASKBAR_HOT : COLOR_TASKBAR);
}

void IconButton::OnPaint(Painter *pPainter)
{
	if(!this->pIcon)
	{
		Button::OnPaint(pPainter);
		return;
	}
	this->PaintBack(pPainter);
	pPainter->DrawImage(Rect((this->iWidth - TASKBAR_ICON_SIZE) / 2, (this->iHeight - TASKBAR_ICON_SIZE) / 2, TASKBAR_ICON_SIZE,
		TASKBAR_ICON_SIZE), this->pIcon);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TaskButton::TaskButton(void)
{
	this->uWindow = 0;
	this->uState = WINDOWSTATE_HIDDEN;
	this->bActive = false;
	this->SetTabStop(false);
}

void TaskButton::Update(const SYSWINDOWINFO *pInfo)
{
	if(this->uWindow != pInfo->uWindow || this->uState != pInfo->uState || this->bActive != pInfo->bActive)
	{
		this->uWindow = pInfo->uWindow;
		this->uState = pInfo->uState;
		this->bActive = pInfo->bActive;
		this->Invalidate();
	}
	this->SetText(pInfo->sTitle);
}

int TaskButton::NeededWidth(void)
{
	return Painter::TextWidth(this->Text()) + 2 * BUTTON_PADDING;
}

void TaskButton::OnPaint(Painter *pPainter)
{
	//Flat, like the icons beside it. The line at the bottom is for each open window, and bright for the active one.
	const bool bHot = this->IsMouseOver();
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight,
		(this->bActive && bHot) ? COLOR_TASKBAR_PRESSED : (this->bActive || bHot) ? COLOR_TASKBAR_HOT : COLOR_TASKBAR);
	pPainter->FillRect(0, this->iHeight - 2, this->iWidth, 2, this->bActive ? COLOR_SELECT : COLOR_TASKBAR_LINE);
	pPainter->DrawTextFit(BUTTON_PADDING, (this->iHeight - Painter::LineHeight()) / 2, this->Text(),
		(this->uState == WINDOWSTATE_MINIMIZED) ? COLOR_TASKBAR_DIM : COLOR_TASKBAR_TEXT, this->iWidth - 2 * BUTTON_PADDING);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Taskbar::Taskbar(void)
	: Run(this)
{
	this->uButtonCount = 0;
	this->uProcessCount = 0;
	this->pMenuBlocks = NULL;
	this->uMenuSignature = 0;
	this->uShortcutCount = 0;
	this->pShortcutEntries = NULL;
	this->uShortcutEntries = 0;
	this->uShortcutSignature = 0;
	this->bOpening = false;

	this->SetBorderStyle(FORMBORDER_NONE);
	this->SetLayer(WINDOW_TOPMOST);
	this->SetShowInTaskbar(false);
	this->SetCanActivate(false);
	this->SetCanClose(false);
	this->SetMinimumSize(1, 1);
	this->SetText("Taskbar");
	this->SetBackColor(COLOR_TASKBAR);

	this->Task.SetText("Task");
	this->Task.SetIcon(Icons::Get(TASK_ICON, TASKBAR_ICON_SIZE));
	this->Task.SetBounds(GAP, BUTTON_TOP, TASK_WIDTH, BUTTON_HEIGHT);
	this->Task.Press.Add(this, &Taskbar::OnTask);
	this->Add(&this->Task);

	this->Speaker.SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
	this->Speaker.Click.Add(this, &Taskbar::OnVolume);
	this->Speaker.Changed.Add(this, &Taskbar::OnVolumeChanged);
	this->Volume.Changed.Add(this, &Taskbar::OnVolumeChanged);
	this->Speaker.Restore();
	this->Add(&this->Speaker);

	this->Clock.SetAutoSize(false);
	this->Clock.SetTextAlign(TEXTALIGN_CENTER);
	this->Clock.SetForeColor(COLOR_TASKBAR_TEXT);
	this->iClockWidth = CLOCK_WIDTH;
	this->Clock.SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
	this->Add(&this->Clock);
	this->LoadShortcuts();

	this->Ticker.Tick.Add(this, &Taskbar::OnTick);
	this->Ticker.Start();
	this->Prefs.Saved.Add(this, &Taskbar::OnSettingsSaved);
	this->MenuChecker.SetInterval(0); //The first time as soon as the desktop is on the screen.
	this->MenuChecker.Tick.Add(this, &Taskbar::OnCheckMenu);
	this->MenuChecker.Start();
	this->UpdateClock();
}

Taskbar::~Taskbar(void)
{
	this->Speaker.Update();
	this->Speaker.Save();
	this->Menu.Clear();
	this->FreeMenuEntries();
	this->FreeShortcuts();
	this->SetButtonCount(0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_TASKBAR);
	pPainter->FillRect(0, 0, this->iWidth, 1, COLOR_TASKBAR_LINE);
}

//It is outside of the work area.
void Taskbar::OnScreenSize(void)
{
	this->SetBounds(0, Application::DesktopHeight() - TASKBAR_HEIGHT, Application::DesktopWidth(), TASKBAR_HEIGHT);
	this->PlaceRight();
	this->Refresh();
}

void Taskbar::OnFontChanged(void)
{
	Form::OnFontChanged();
	this->PlaceRight();
	this->PlaceButtons(); //The titles have another width.
}

void Taskbar::OnDesktopChanged(uint uWindow)
{
	this->Refresh();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::Started(uint uProcessId)
{
	if(this->uProcessCount < MAX_PROCESSES && !this->IsStarted(uProcessId))
	{
		this->uProcesses[this->uProcessCount++] = uProcessId;
	}
	this->Refresh();
}

bool Taskbar::IsStarted(uint uProcessId)
{
	for(uint uIndex = 0; uIndex < this->uProcessCount; uIndex++)
	{
		if(this->uProcesses[uIndex] == uProcessId)
		{
			return true;
		}
	}
	return false;
}

//Buttons are kept as long as they are needed: one can be in the middle of a click when the windows change.
void Taskbar::SetButtonCount(uint uCount)
{
	while(this->uButtonCount > uCount)
	{
		TaskButton *pButton = this->pButtons[--this->uButtonCount];
		this->Remove(pButton);
		delete pButton;
	}
	while(this->uButtonCount < uCount)
	{
		TaskButton *pButton = new TaskButton();
		pButton->Click.Add(this, &Taskbar::OnWindowButton);
		this->pButtons[this->uButtonCount++] = pButton;
		this->Add(pButton);
	}
}

void Taskbar::Refresh(void)
{
	SYSWINDOWINFO Windows[MAX_WINDOWS];
	uint uCount = Desktop::List(Windows, MAX_WINDOWS);
	uCount = (uCount > MAX_WINDOWS) ? MAX_WINDOWS : uCount;

	//The windows that get a button, in the order they were made: they do not move around when one is activated.
	const SYSWINDOWINFO *pShown[MAX_TASK_BUTTONS];
	uint uShown = 0;
	for(uint uIndex = 0; uIndex < uCount && uShown < MAX_TASK_BUTTONS; uIndex++)
	{
		const SYSWINDOWINFO *pInfo = &Windows[uIndex];
		if(!(pInfo->uFlags & WINDOW_NOTASKBAR) && this->uProcessCount < MAX_PROCESSES && !this->IsStarted(pInfo->uProcessId)
			&& pInfo->uProcessId != GetProcessId())
		{
			this->uProcesses[this->uProcessCount++] = pInfo->uProcessId; //Whoever started it: also one from the shell, or a service.
		}
		if(!this->IsStarted(pInfo->uProcessId) || (pInfo->uFlags & WINDOW_NOTASKBAR) || pInfo->uState == WINDOWSTATE_HIDDEN)
		{
			continue;
		}
		uint uAt = uShown++;
		while(uAt > 0 && pShown[uAt - 1]->uWindow > pInfo->uWindow)
		{
			pShown[uAt] = pShown[uAt - 1];
			uAt--;
		}
		pShown[uAt] = pInfo;
	}

	this->SetButtonCount(uShown);
	for(uint uIndex = 0; uIndex < uShown; uIndex++)
	{
		this->pButtons[uIndex]->Update(pShown[uIndex]);
	}
	this->PlaceButtons();
}

//Each button is as wide as its title. Without room for all of them the widest ones get smaller first, so that short titles stay whole.
void Taskbar::PlaceButtons(void)
{
	const int iLeft = GAP + TASK_WIDTH + 2 * GAP;
	const int iRoom = this->Width() - this->iClockWidth - (int)(this->uShortcutCount + 1) * SHORTCUT_WIDTH - GAP - iLeft;
	int iWidths[MAX_TASK_BUTTONS];
	int iLimit = MAX_BUTTON_WIDTH + 1;
	int iTotal;
	for(uint uIndex = 0; uIndex < this->uButtonCount; uIndex++)
	{
		const int iNeeded = this->pButtons[uIndex]->NeededWidth();
		iWidths[uIndex] = (iNeeded > MIN_BUTTON_WIDTH) ? iNeeded : MIN_BUTTON_WIDTH;
	}
	do
	{
		iLimit--;
		iTotal = 0;
		for(uint uIndex = 0; uIndex < this->uButtonCount; uIndex++)
		{
			iTotal += ((iWidths[uIndex] < iLimit) ? iWidths[uIndex] : iLimit) + GAP;
		}
	} while(iTotal > iRoom && iLimit > 1);

	int iX = iLeft;
	for(uint uIndex = 0; uIndex < this->uButtonCount; uIndex++)
	{
		const int iWidth = (iWidths[uIndex] < iLimit) ? iWidths[uIndex] : iLimit;
		this->pButtons[uIndex]->SetBounds(iX, BUTTON_TOP, iWidth, BUTTON_HEIGHT);
		iX += iWidth + GAP;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An icon for each file of AppData\Desktop\Taskbar, at the left of the loudspeaker in the order of their names.
void Taskbar::LoadShortcuts(void)
{
	this->FreeShortcuts();
	char sDirectory[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_TASKBAR, sDirectory);
	this->uShortcutSignature = DesktopFiles::Signature(DESKTOP_TASKBAR);
	this->pShortcutEntries = DesktopFiles::ReadEntries(sDirectory, TASKBAR_ICON_SIZE, &this->uShortcutEntries);

	const uint uCount = (this->uShortcutEntries > MAX_SHORTCUTS) ? MAX_SHORTCUTS : this->uShortcutEntries;
	while(this->uShortcutCount < uCount)
	{
		DesktopEntry *pEntry = &this->pShortcutEntries[this->uShortcutCount];
		IconButton *pButton = new IconButton();
		pButton->SetText(pEntry->sLabel);
		pButton->SetIcon(pEntry->pIcon);
		pButton->SetTag(pEntry);
		pButton->SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
		pButton->Click.Add(this, &Taskbar::OnShortcut);
		this->pShortcuts[this->uShortcutCount++] = pButton;
		this->Add(pButton);
	}
	this->PlaceRight();
}

void Taskbar::PlaceRight(void)
{
	const int iClock = this->Width() - this->iClockWidth;
	this->Clock.SetBounds(iClock, (TASKBAR_HEIGHT - Painter::LineHeight()) / 2, this->iClockWidth, Painter::LineHeight());
	const int iSpeaker = iClock - SHORTCUT_WIDTH;
	this->Speaker.SetBounds(iSpeaker, BUTTON_TOP, SHORTCUT_WIDTH, BUTTON_HEIGHT);
	for(uint uIndex = 0; uIndex < this->uShortcutCount; uIndex++)
	{
		this->pShortcuts[uIndex]->SetBounds(iSpeaker - (int)(this->uShortcutCount - uIndex) * SHORTCUT_WIDTH, BUTTON_TOP, SHORTCUT_WIDTH,
			BUTTON_HEIGHT);
	}
}

void Taskbar::FreeShortcuts(void)
{
	while(this->uShortcutCount > 0)
	{
		IconButton *pButton = this->pShortcuts[--this->uShortcutCount];
		this->Remove(pButton);
		delete pButton;
	}
	DesktopFiles::FreeEntries(this->pShortcutEntries, this->uShortcutEntries);
	this->pShortcutEntries = NULL;
	this->uShortcutEntries = 0;
}

void Taskbar::CheckShortcuts(void)
{
	if(this->bOpening)
	{
		return;
	}
	for(uint uIndex = 0; uIndex < this->uShortcutCount; uIndex++)
	{
		if(this->pShortcuts[uIndex]->IsHeld())
		{
			return;
		}
	}
	if(DesktopFiles::Signature(DESKTOP_TASKBAR) != this->uShortcutSignature)
	{
		this->LoadShortcuts();
		this->Refresh(); //The buttons of the windows have more room now, or less.
	}
}

void Taskbar::OnShortcut(Component *pSender)
{
	if(this->bOpening)
	{
		return;
	}
	this->bOpening = true;
	DesktopFiles::Open((const DesktopEntry *)static_cast<IconButton *>(pSender)->Tag(), this, this);
	this->bOpening = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::OpenMenu(bool bSelectFirst)
{
	//At the top of the button: there is no room below it, so the menu opens above it.
	if(!this->Menu.First())
	{
		this->BuildMenu();
	}
	this->Menu.Show(&this->Task, 0, 0, bSelectFirst);
}

void Taskbar::OnTask(Component *pSender)
{
	if(this->Menu.IsOpen())
	{
		this->Menu.Close();
	}
	else if(!this->Menu.WasJustClosed()) //By this press.
	{
		this->OpenMenu(false);
	}
}

void Taskbar::OnMenuKey(void)
{
	if(this->Menu.IsOpen())
	{
		this->Menu.Close();
	}
	else{
		this->OpenMenu(true); //Ready for the arrow keys.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::FreeMenuEntries(void)
{
	while(this->pMenuBlocks)
	{
		MenuBlock *pBlock = this->pMenuBlocks;
		this->pMenuBlocks = pBlock->pNext;
		DesktopFiles::FreeEntries(pBlock->pEntries, pBlock->uCount);
		delete pBlock;
	}
}

//The shortcuts and the other files of AppData\Desktop\Menu, its directories as submenus, then Run..., Preferences... and Exit.
void Taskbar::BuildMenu(void)
{
	this->Menu.Clear();
	this->FreeMenuEntries();
	this->uMenuSignature = DesktopFiles::Signature(DESKTOP_MENU, true);
	char sDirectory[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_MENU, sDirectory);
	this->AddDirectory(&this->Menu, sDirectory, 0);
	if(this->Menu.First())
	{
		this->Menu.AddSeparator();
	}
	this->Menu.Add("Run...", this, &Taskbar::OnRun);
	this->Menu.Add("Preferences...", this, &Taskbar::OnPreferences);
	this->Menu.AddSeparator();
	//this->Menu.Add("About " TOS_APP_NAME, this, &Taskbar::OnAbout);
	this->Menu.Add("Exit", this, &Taskbar::OnExit);
}


//Builds the menu at the start and when its files have changed, but not while it is used.
void Taskbar::OnCheckMenu(Component *pSender)
{
	this->MenuChecker.SetInterval(MENU_INTERVAL);
	if(this->bOpening || this->Menu.IsOpen())
	{
		return;
	}
	if(!this->Menu.First() || DesktopFiles::Signature(DESKTOP_MENU, true) != this->uMenuSignature)
	{
		this->BuildMenu();
	}
}

void Taskbar::AddDirectory(ContextMenu *pMenu, const char *sDirectory, uint uDepth)
{
	uint uCount = 0;
	DesktopEntry *pEntries = DesktopFiles::ReadEntries(sDirectory, ICONS_SMALL, &uCount);
	if(!pEntries)
	{
		return;
	}
	MenuBlock *pBlock = new MenuBlock;
	pBlock->pEntries = pEntries;
	pBlock->uCount = uCount;
	pBlock->pNext = this->pMenuBlocks;
	this->pMenuBlocks = pBlock;

	for(uint i = 0; i < uCount; i++)
	{
		DesktopEntry *pEntry = &pEntries[i];
		if(pEntry->uKind == ENTRY_DIRECTORY && uDepth + 1 < MAX_MENU_DEPTH)
		{
			ContextMenu *pSub = pMenu->AddSubMenu(pEntry->sLabel);
			MenuItem *pItem = pMenu->First();
			while(pMenu->Next(pItem))
			{
				pItem = pMenu->Next(pItem);
			}
			pItem->SetImage(pEntry->pIcon);
			this->AddDirectory(pSub, pEntry->sPath, uDepth + 1);
			if(!pSub->First())
			{
				pSub->Add("(empty)")->SetEnabled(false);
			}
		}
		else
		{
			MenuItem *pItem = pMenu->Add(pEntry->sLabel, this, &Taskbar::OnMenuEntry);
			pItem->SetTag(pEntry);
			pItem->SetImage(pEntry->pIcon);
		}
	}
}

void Taskbar::OnMenuEntry(Component *pSender)
{
	MenuItem *pItem = static_cast<MenuItem *>(pSender);
	const bool bBefore = this->bOpening;
	this->bOpening = true;
	DesktopFiles::Open((const DesktopEntry *)pItem->Tag(), this, this);
	this->bOpening = bBefore;
}

void Taskbar::OnRun(Component *pSender)
{
	this->Run.Open();
}

void Taskbar::OpenPreferences(void)
{
	this->Prefs.Open();
}

void Taskbar::OnPreferences(Component *pSender)
{
	this->OpenPreferences();
}

void Taskbar::OnSettingsSaved(Component *pSender)
{
	this->SettingsSaved.Raise(this);
}

void Taskbar::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	const bool bBefore = this->bOpening;
	this->bOpening = true; //The item that was chosen has to stay until this is done.
	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	this->bOpening = bBefore;
}

void Taskbar::OnExit(Component *pSender)
{
	Application::Exit(); //The kernel terminates the processes on the desktop when it closes.
}

void Taskbar::OnWindowButton(Component *pSender)
{
	const TaskButton *pButton = static_cast<TaskButton *>(pSender);
	if(pButton->uState == WINDOWSTATE_MINIMIZED)
	{
		Desktop::SetState(pButton->uWindow, WINDOWSTATE_NORMAL); //Displayed again, and active.
	}
	else if(pButton->bActive)
	{
		Desktop::SetState(pButton->uWindow, WINDOWSTATE_MINIMIZED);
	}
	else{
		Desktop::Activate(pButton->uWindow);
	}
}

//A click on the taskbar does not take the keys from the form, so a second click finds it open.
void Taskbar::OnVolume(Component *pSender)
{
	if(this->Volume.IsOpen())
	{
		this->Volume.Close();
	}
	else{
		this->Volume.Open(this->Left() + this->Speaker.Left() + this->Speaker.Width(), this->Top());
	}
}

void Taskbar::OnVolumeChanged(Component *pSender)
{
	this->Speaker.Update();
	this->Volume.Update();
}

void Taskbar::OnTick(Component *pSender)
{
	this->UpdateClock();
	this->Speaker.Check();
	if(this->Volume.IsOpen())
	{
		this->Volume.Update();
	}
	this->CheckShortcuts();

	//Processes that ended are forgotten, which also frees what the kernel keeps of them.
	bool bEnded = false;
	for(uint uIndex = 0; uIndex < this->uProcessCount; )
	{
		int iExitCode;
		if(WaitProcess(this->uProcesses[uIndex], 0, &iExitCode) != PROCESS_RUNNING)
		{
			this->uProcesses[uIndex] = this->uProcesses[--this->uProcessCount];
			bEnded = true;
		}
		else{
			uIndex++;
		}
	}
	if(bEnded)
	{
		this->Refresh();
	}
}

void Taskbar::UpdateClock(void)
{
	SystemTime Time;
	GetTime(&Time);
	if(Application::RefreshPrefs())
	{
		Desktop::PreferencesChanged(); //Someone changed the files, like with Notepad: the other applications do not look at them.
	}
	char sClock[PREFERENCES_TEXT_SIZE];
	Application::Prefs()->FormatTime(&Time, false, sClock, sizeof(sClock));
	this->Clock.SetText(sClock);

	const int iNeeded = Painter::TextWidth(sClock) + 2 * CLOCK_MARGIN;
	const int iWidth = (iNeeded > CLOCK_WIDTH) ? iNeeded : CLOCK_WIDTH;
	if(iWidth != this->iClockWidth)
	{
		this->iClockWidth = iWidth;
		this->PlaceRight();
		this->Refresh(); //The buttons of the windows have more room now, or less.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
