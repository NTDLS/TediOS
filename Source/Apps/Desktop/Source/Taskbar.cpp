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
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_TASKBAR		RGB(32, 40, 52)
#define COLOR_TASKBAR_LINE	RGB(80, 96, 120)
#define BUTTON_TOP			4
#define BUTTON_HEIGHT		(TASKBAR_HEIGHT - 2 * BUTTON_TOP)
#define TASK_WIDTH			64
#define CLOCK_WIDTH			80
#define MAX_BUTTON_WIDTH	180
#define GAP					4
#define MAX_WINDOWS			64		//That the taskbar looks at.
#define MAX_LISTED			128		//Programs, to find the one that started another.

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

void TaskButton::OnPaint(Painter *pPainter)
{
	const bool bHot = this->IsMouseOver();
	uint uBack = this->bActive ? COLOR_BUTTON_PRESSED : bHot ? COLOR_BUTTON_HOT : COLOR_BUTTON;
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, uBack);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, (this->bActive || bHot) ? COLOR_SELECT : COLOR_BUTTON_BORDER);
	if(this->bActive)
	{
		pPainter->FillRect(1, this->iHeight - 3, this->iWidth - 2, 2, COLOR_SELECT);
	}
	pPainter->DrawTextFit(8, (this->iHeight - LINE_HEIGHT) / 2, this->Text(),
		(this->uState == WINDOWSTATE_MINIMIZED) ? COLOR_GRAY_TEXT : COLOR_TEXT, this->iWidth - 16);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Taskbar::Taskbar(void)
	: Run(this)
{
	this->uButtonCount = 0;
	this->uProgramCount = 0;
	this->pMenuBlocks = NULL;

	this->SetBorderStyle(FORMBORDER_NONE);
	this->SetLayer(WINDOW_TOPMOST);
	this->SetShowInTaskbar(false);
	this->SetCanActivate(false);
	this->SetCanClose(false);
	this->SetMinimumSize(1, 1);
	this->SetText("Taskbar");
	this->SetBackColor(COLOR_TASKBAR);

	this->Task.SetText("Task");
	this->Task.SetTabStop(false);
	this->Task.SetBounds(GAP, BUTTON_TOP, TASK_WIDTH, BUTTON_HEIGHT);
	this->Task.Click.Add(this, &Taskbar::OnTask);
	this->Add(&this->Task);

	this->Clock.SetAutoSize(false);
	this->Clock.SetTextAlign(TEXTALIGN_CENTER);
	this->Clock.SetForeColor(COLOR_WINDOW);
	this->Clock.SetBounds(this->Width() - CLOCK_WIDTH, (TASKBAR_HEIGHT - LINE_HEIGHT) / 2, CLOCK_WIDTH, LINE_HEIGHT);
	this->Clock.SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
	this->Add(&this->Clock);



	this->Ticker.Tick.Add(this, &Taskbar::OnTick);
	this->Ticker.Start();
	this->UpdateClock();
}

Taskbar::~Taskbar(void)
{
	this->Menu.Clear();
	this->FreeMenuEntries();
	this->SetButtonCount(0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_TASKBAR);
	pPainter->FillRect(0, 0, this->iWidth, 1, COLOR_TASKBAR_LINE);
}

void Taskbar::OnDesktopChanged(uint uWindow)
{
	this->Refresh();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::Started(uint uProgramId)
{
	if(this->uProgramCount < MAX_PROGRAMS && !this->IsStarted(uProgramId))
	{
		this->uPrograms[this->uProgramCount++] = uProgramId;
	}
	this->Refresh();
}

bool Taskbar::IsStarted(uint uProgramId)
{
	for(uint uIndex = 0; uIndex < this->uProgramCount; uIndex++)
	{
		if(this->uPrograms[uIndex] == uProgramId)
		{
			return true;
		}
	}
	return false;
}



bool Taskbar::IsDescendant(uint uProgramId)
{
	static PROGRAMINFO Programs[MAX_LISTED];
	uint uCount = ListPrograms(Programs, MAX_LISTED);
	uCount = (uCount > MAX_LISTED) ? MAX_LISTED : uCount;
	for(uint uStep = 0; uStep < uCount && uProgramId; uStep++)
	{
		uint uParentId = 0;
		for(uint uIndex = 0; uIndex < uCount; uIndex++)
		{
			uParentId = (Programs[uIndex].uId == uProgramId) ? Programs[uIndex].uParentId : uParentId;
		}
		if(uParentId && this->IsStarted(uParentId))
		{
			return true;
		}
		uProgramId = uParentId;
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
		if(!(pInfo->uFlags & WINDOW_NOTASKBAR) && this->uProgramCount < MAX_PROGRAMS && !this->IsStarted(pInfo->uProgramId)
			&& this->IsDescendant(pInfo->uProgramId))
		{
			this->uPrograms[this->uProgramCount++] = pInfo->uProgramId; //Also when the one that started it ends first.
		}
		if(!this->IsStarted(pInfo->uProgramId) || (pInfo->uFlags & WINDOW_NOTASKBAR) || pInfo->uState == WINDOWSTATE_HIDDEN)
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
	const int iLeft = GAP + TASK_WIDTH + 2 * GAP;
	const int iRoom = this->Width() - CLOCK_WIDTH - GAP - iLeft;
	int iWidth = uShown ? (iRoom / (int)uShown) - GAP : 0;
	iWidth = (iWidth > MAX_BUTTON_WIDTH) ? MAX_BUTTON_WIDTH : iWidth;
	for(uint uIndex = 0; uIndex < uShown; uIndex++)
	{
		this->pButtons[uIndex]->Update(pShown[uIndex]);
		this->pButtons[uIndex]->SetBounds(iLeft + (int)uIndex * (iWidth + GAP), BUTTON_TOP, iWidth, BUTTON_HEIGHT);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::OpenMenu(bool bSelectFirst)
{
	//At the top of the button: there is no room below it, so the menu opens above it.
	this->BuildMenu();
	this->Menu.Show(&this->Task, 0, 0, bSelectFirst);
}

void Taskbar::OnTask(Component *pSender)
{
	this->OpenMenu(false);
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

//The shortcuts and the other files of AppData\Desktop\Menu, its folders as submenus, then Run... and Exit.
void Taskbar::BuildMenu(void)
{
	this->Menu.Clear();
	this->FreeMenuEntries();
	char sFolder[PROGRAM_MAX_PATH];
	DesktopFiles::Folder(DESKTOP_MENU, sFolder);
	this->AddFolder(&this->Menu, sFolder, 0);
	if(this->Menu.First())
	{
		this->Menu.AddSeparator();
	}
	this->Menu.Add("Run...", this, &Taskbar::OnRun);
	this->Menu.AddSeparator();
	this->Menu.Add("Exit", this, &Taskbar::OnExit);
}

void Taskbar::AddFolder(ContextMenu *pMenu, const char *sFolder, uint uDepth)
{
	uint uCount = 0;
	DesktopEntry *pEntries = DesktopFiles::ReadEntries(sFolder, ICONS_SMALL, &uCount);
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
		if(pEntry->uKind == ENTRY_FOLDER && uDepth + 1 < MAX_MENU_DEPTH)
		{
			ContextMenu *pSub = pMenu->AddSubMenu(pEntry->sLabel);
			MenuItem *pItem = pMenu->First();
			while(pMenu->Next(pItem))
			{
				pItem = pMenu->Next(pItem);
			}
			pItem->SetImage(pEntry->pIcon);
			this->AddFolder(pSub, pEntry->sPath, uDepth + 1);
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
	DesktopFiles::Open((const DesktopEntry *)pItem->Tag(), this, this);
}

void Taskbar::OnRun(Component *pSender)
{
	this->Run.Open();
}

void Taskbar::OnExit(Component *pSender)
{
	Application::Exit(); //The kernel ends the programs on the desktop when it closes.
}

void Taskbar::OnWindowButton(Component *pSender)
{
	const TaskButton *pButton = static_cast<TaskButton *>(pSender);
	if(pButton->uState == WINDOWSTATE_MINIMIZED)
	{
		Desktop::SetState(pButton->uWindow, WINDOWSTATE_NORMAL); //Shown again, and active.
	}
	else if(pButton->bActive)
	{
		Desktop::SetState(pButton->uWindow, WINDOWSTATE_MINIMIZED);
	}
	else{
		Desktop::Activate(pButton->uWindow);
	}
}

void Taskbar::OnTick(Component *pSender)
{
	this->UpdateClock();

	//Programs that ended are forgotten, which also frees what the kernel keeps of them.
	bool bEnded = false;
	for(uint uIndex = 0; uIndex < this->uProgramCount; )
	{
		int iExitCode;
		if(WaitProgram(this->uPrograms[uIndex], 0, &iExitCode) != PROGRAM_RUNNING)
		{
			this->uPrograms[uIndex] = this->uPrograms[--this->uProgramCount];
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
	char sClock[16];
	snprintf(sClock, sizeof(sClock), "%02d:%02d", Time.Hour, Time.Minute);
	this->Clock.SetText(sClock);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
