////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TASKMAN_ENTRY_CPP_
#define _TASKMAN_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Task Manager: displays the running processes and how busy the CPUs are. It can terminate a process, or bring it to the front.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "Tasks.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define GAP				8
#define CHARTS_HEIGHT	150
#define BUTTON_WIDTH	128
#define BUTTON_HEIGHT	26
#define SPEED_COUNT		3
#define SPEED_PAUSED	SPEED_COUNT

static const struct {
	const char *sText;
	int iWidth;
	bool bRight;
} gColumns[TASKFIELD_COUNT] = {
	{ "Name", 0, false },
	{ "Application", 136, false },
	{ "Id", 48, true },
	{ "State", 72, false },
	{ "CPU", 64, true },
	{ "Time", 80, true },
	{ "Threads", 72, true },
	{ "Memory", 80, true }
};

static const struct {
	const char *sText;
	uint uTime;					//Milliseconds between two updates.
} gSpeeds[SPEED_COUNT + 1] = {
	{ "&Fast", 500 },
	{ "&Normal", 1000 },
	{ "&Slow", 3000 },
	{ "&Paused", 0 }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TaskForm : public Form {
public:
	TaskForm(void) : Saved("TaskMan")
	{
		this->iSpeed = this->Saved.Get("speed", 1);
		this->iSpeed = (this->iSpeed < 0 || this->iSpeed > SPEED_PAUSED) ? 1 : this->iSpeed;
		this->bEachCpu = this->Saved.Get("each_cpu", 0) != 0;
		this->bAll = this->Saved.Get("all", 1) != 0;
		this->SetText("Task Manager");
		this->SetMinimumSize(480, 360);

		ContextMenu *pFile = this->Bar.Add("&File");
		pFile->Add("E&xit", this, &TaskForm::OnExit);
		ContextMenu *pTask = this->Bar.Add("&Task");	//Also on a right click in the list.
		this->pFrontItem = pTask->Add("&Bring to front", this, &TaskForm::OnFront);
		this->pFrontItem->SetShortcut(KEY_RETURN, 0);
		this->pEndItem = pTask->Add("&End", this, &TaskForm::OnEnd);
		this->pEndItem->SetShortcut(KEY_DELETE, 0);

		ContextMenu *pView = this->Bar.Add("&View");
		this->pEachItem = pView->Add("One chart for each &CPU", this, &TaskForm::OnEachCpu);
		this->pAllItem = pView->Add("&Also processes without a window", this, &TaskForm::OnAll);
		pView->AddSeparator();
		for(int iItem = 0; iItem <= SPEED_PAUSED; iItem++)
		{
			this->pSpeedItems[iItem] = pView->Add(gSpeeds[iItem].sText, this, &TaskForm::OnSpeed);
		}
		pView->AddSeparator();
		pView->Add("&Update now", this, &TaskForm::OnTick)->SetShortcut(KEY_F5, 0);
		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&About " TOS_APP_NAME, this, &TaskForm::OnAbout);

		this->SetMainMenu(&this->Bar);
		this->SetStatusBar(&this->Status);
		this->iCpuPanel = this->Status.AddPanel(96);
		this->iMemoryPanel = this->Status.AddPanel(200);

		this->AllCpus.SetText("CPU");
		this->Add(&this->AllCpus);
		for(int iCpu = 0; iCpu < this->Running.Cpus(); iCpu++)
		{
			char sText[16];
			snprintf(sText, sizeof(sText), "CPU %d", iCpu);
			this->EachCpu[iCpu].SetText(sText);
			this->Add(&this->EachCpu[iCpu]);
		}
		this->Memory.SetText("Memory");
		this->Memory.SetForeColor(RGB(90, 160, 250));
		this->Add(&this->Memory);

		for(int iColumn = 0; iColumn < TASKFIELD_COUNT; iColumn++)
		{
			this->List.AddColumn(gColumns[iColumn].sText, gColumns[iColumn].iWidth, gColumns[iColumn].bRight);
		}
		const int iSort = this->Saved.Get("sort", TASKFIELD_CPU);
		this->List.SetSort((iSort < 0 || iSort >= TASKFIELD_COUNT) ? TASKFIELD_CPU : iSort, this->Saved.Get("sort_down", 1) != 0);
		this->List.SetContextMenu(pTask);
		this->List.SelectedRowChanged.Add(this, &TaskForm::OnSelected);
		this->List.RowActivated.Add(this, &TaskForm::OnFront);
		this->List.SortClicked.Add(this, &TaskForm::OnSort);
		this->Add(&this->List);

		this->Front.SetText("&Bring to front");
		this->Front.Click.Add(this, &TaskForm::OnFront);
		this->Add(&this->Front);
		this->EndTask.SetText("&End task");
		this->EndTask.Click.Add(this, &TaskForm::OnEnd);
		this->Add(&this->EndTask);

		this->Clock.Tick.Add(this, &TaskForm::OnTick);
		this->Resize.Add(this, &TaskForm::OnResized);
		this->Place();
		this->ShowSettings();
		this->OnTick(NULL);
		this->List.Focus();
	}

protected:
	virtual bool OnClosing(void)
	{
		if(this->WindowState() == WINDOWSTATE_NORMAL)
		{
			const Rect rWindow = this->Bounds();
			this->Saved.Set("x", rWindow.iX);
			this->Saved.Set("y", rWindow.iY);
			this->Saved.Set("width", rWindow.iWidth);
			this->Saved.Set("height", rWindow.iHeight);
		}
		this->Saved.Save();
		return Form::OnClosing();
	}

private:
	//Where it was the last time, if that is on the screen.
	void Place(void)
	{
		SYSDESKTOPINFO Desktop;
		const int iWidth = this->Saved.Get("width", 0);
		const int iHeight = this->Saved.Get("height", 0);
		const int iX = this->Saved.Get("x", 0);
		const int iY = this->Saved.Get("y", 0);
		if(Desktop::GetInfo(&Desktop) && iWidth >= 480 && iHeight >= 360 && iX >= 0 && iY >= 0 && iX + iWidth <= (int)Desktop.uWidth
			&& iY + iHeight <= (int)Desktop.uHeight)
		{
			this->SetBounds(iX, iY, iWidth, iHeight);
		}
		else{
			this->SetClientSize(760, 520);
		}
	}

	void OnResized(Component *pSender)
	{
		const Rect rAll = this->ContentRect();
		const int iLeft = rAll.iX + GAP;
		const int iWidth = rAll.iWidth - 2 * GAP;
		const int iTop = rAll.iY + GAP;
		const int iCpuWidth = (iWidth - GAP) * 2 / 3;
		this->AllCpus.SetBounds(iLeft, iTop, iCpuWidth, CHARTS_HEIGHT);
		this->AllCpus.SetVisible(!this->bEachCpu);
		this->Memory.SetBounds(iLeft + iCpuWidth + GAP, iTop, iWidth - iCpuWidth - GAP, CHARTS_HEIGHT);

		//In rows, wider than high.
		const int iCpus = this->Running.Cpus();
		const int iRows = (iCpus <= 2) ? 1 : (iCpus <= 8) ? 2 : (iCpus <= 18) ? 3 : 4;
		const int iColumns = (iCpus + iRows - 1) / iRows;
		for(int iCpu = 0; iCpu < iCpus; iCpu++)
		{
			const int iX = (iCpu % iColumns) * (iCpuWidth + 4) / iColumns;
			const int iNextX = (iCpu % iColumns + 1) * (iCpuWidth + 4) / iColumns;
			const int iY = (iCpu / iColumns) * (CHARTS_HEIGHT + 4) / iRows;
			const int iNextY = (iCpu / iColumns + 1) * (CHARTS_HEIGHT + 4) / iRows;
			this->EachCpu[iCpu].SetBounds(iLeft + iX, iTop + iY, iNextX - iX - 4, iNextY - iY - 4);
			this->EachCpu[iCpu].SetVisible(this->bEachCpu);
		}

		const int iListTop = iTop + CHARTS_HEIGHT + GAP;
		const int iButtonTop = rAll.Bottom() - GAP - BUTTON_HEIGHT;
		this->List.SetBounds(iLeft, iListTop, iWidth, iButtonTop - GAP - iListTop);
		this->EndTask.SetBounds(iLeft + iWidth - BUTTON_WIDTH, iButtonTop, BUTTON_WIDTH, BUTTON_HEIGHT);
		this->Front.SetBounds(iLeft + iWidth - 2 * BUTTON_WIDTH - GAP, iButtonTop, BUTTON_WIDTH, BUTTON_HEIGHT);
	}

	//The checks in the menu, the timer and the charts.
	void ShowSettings(void)
	{
		this->pEachItem->SetChecked(this->bEachCpu);
		this->pAllItem->SetChecked(this->bAll);
		for(int iItem = 0; iItem <= SPEED_PAUSED; iItem++)
		{
			this->pSpeedItems[iItem]->SetChecked(iItem == this->iSpeed);
		}
		this->Clock.Stop();
		if(this->iSpeed != SPEED_PAUSED)
		{
			this->Clock.SetInterval(gSpeeds[this->iSpeed].uTime);
			this->Clock.Start();
		}
		this->OnResized(NULL);
		this->Saved.Set("speed", this->iSpeed);
		this->Saved.Set("each_cpu", this->bEachCpu);
		this->Saved.Set("all", this->bAll);
		this->Saved.Set("sort", this->List.SortColumn());
		this->Saved.Set("sort_down", this->List.SortDown());
		this->Saved.Save();
	}

	//Measures, and displays it.
	void OnTick(Component *pSender)
	{
		this->Running.Update();
		this->AllCpus.AddValue(this->Running.Load());
		for(int iCpu = 0; iCpu < this->Running.Cpus(); iCpu++)
		{
			this->EachCpu[iCpu].AddValue(this->Running.CpuLoad(iCpu));
		}
		const uint uUsed = (uint)(this->Running.MemoryUsed() >> 10);
		const uint uTotal = (uint)(this->Running.MemoryTotal() >> 10);
		char sText[48];
		this->Memory.AddValue(uTotal ? (int)(uUsed / (uTotal / LINECHART_FULL + 1)) : 0);
		snprintf(sText, sizeof(sText), "%u of %u MB", (uUsed + 512) >> 10, (uTotal + 512) >> 10);
		this->Memory.SetValueText(sText);
		this->Status.SetPanelText(this->iMemoryPanel, sText);
		snprintf(sText, sizeof(sText), "CPU %d%%", (this->Running.Load() + 5) / 10);
		this->Status.SetPanelText(this->iCpuPanel, sText);
		this->ShowList();
	}

	void ShowList(void)
	{
		static const char *gStates[] = { "Running", "Waiting" };
		const uint uSelected = this->List.RowTag(this->List.SelectedRow());
		this->Running.Sort(this->List.SortColumn(), this->List.SortDown());
		int iRows = 0;
		uint uThreads = 0;
		for(int iTask = 0; iTask < this->Running.Count(); iTask++)
		{
			iRows += (this->bAll || this->Running.Get(iTask)->uWindow) ? 1 : 0;
			uThreads += this->Running.Get(iTask)->Info.uThreads;
		}
		this->List.SetRowCount(iRows);
		int iRow = 0;
		char sText[48];
		for(int iTask = 0; iTask < this->Running.Count(); iTask++)
		{
			const TASK *pTask = this->Running.Get(iTask);
			if(!this->bAll && !pTask->uWindow)
			{
				continue;
			}
			const PROCESSINFO *pInfo = &pTask->Info;
			this->List.SetRowTag(iRow, pInfo->uId);
			this->List.SetCell(iRow, TASKFIELD_NAME, pTask->uWindow ? pTask->sTitle : Tasks::FileName(pTask));
			this->List.SetCell(iRow, TASKFIELD_APPLICATION, Tasks::FileName(pTask));
			snprintf(sText, sizeof(sText), "%u", pInfo->uId);
			this->List.SetCell(iRow, TASKFIELD_ID, sText);
			this->List.SetCell(iRow, TASKFIELD_STATE, (pInfo->uState <= PROCESSSTATE_WAITING) ? gStates[pInfo->uState] : "");
			snprintf(sText, sizeof(sText), "%d.%d%%", pTask->iCpu / 10, pTask->iCpu % 10);
			this->List.SetCell(iRow, TASKFIELD_CPU, sText);
			const uint uSeconds = pInfo->uCpuTime / 1000;
			snprintf(sText, sizeof(sText), "%u:%02u:%02u", uSeconds / 3600, uSeconds / 60 % 60, uSeconds % 60);
			this->List.SetCell(iRow, TASKFIELD_TIME, sText);
			snprintf(sText, sizeof(sText), "%u", pInfo->uThreads);
			this->List.SetCell(iRow, TASKFIELD_THREADS, sText);
			snprintf(sText, sizeof(sText), "%u KB", (uint)(pInfo->uMemory >> 10));
			this->List.SetCell(iRow, TASKFIELD_MEMORY, sText);
			iRow++;
		}
		this->List.SelectTag(uSelected);
		this->OnSelected(NULL);
		snprintf(sText, sizeof(sText), "%d processes, %u threads", this->Running.Count(), uThreads);
		this->Status.SetText(sText);
	}

	const TASK *Selected(void) { return this->Running.Find(this->List.RowTag(this->List.SelectedRow())); }

	void OnSelected(Component *pSender)
	{
		const TASK *pTask = this->Selected();
		const bool bFront = pTask && (pTask->uWindow || !pTask->bSystem);
		const bool bEnd = pTask && !pTask->bSystem;
		if(this->Front.Enabled() != bFront || this->EndTask.Enabled() != bEnd)
		{
			this->Front.SetEnabled(bFront);
			this->EndTask.SetEnabled(bEnd);
		}
		this->pFrontItem->SetEnabled(bFront);
		this->pEndItem->SetEnabled(bEnd);
	}

	void OnFront(Component *pSender)
	{
		const TASK *pTask = this->Selected();
		if(pTask && this->Front.Enabled() && !Tasks::BringToFront(pTask))
		{
			MessageBox::Show(this, "This application has nothing to display.", "Bring to front", MB_OK, ICON_INFORMATION);
		}
	}

	void OnEnd(Component *pSender)
	{
		const TASK *pTask = this->Selected();
		if(!pTask || pTask->bSystem)
		{
			return;
		}
		//The list goes on while the question is open, so remember which one it was.
		const uint uId = pTask->Info.uId;
		char sText[200];
		snprintf(sText, sizeof(sText), "Terminate %s?", pTask->uWindow ? pTask->sTitle : Tasks::FileName(pTask));
		if(MessageBox::Show(this, sText, "End task", MB_YESNO, ICON_WARNING) != DIALOG_YES)
		{
			return;
		}
		if(uId == GetProcessId())
		{
			this->Close(); //Itself: with the settings saved.
			return;
		}
		pTask = this->Running.Find(uId);
		if(pTask)
		{
			Tasks::End(pTask);
		}
		this->OnTick(NULL);
	}

	void OnSort(Component *pSender)
	{
		this->ShowList();
		this->ShowSettings();
	}

	void OnEachCpu(Component *pSender)
	{
		this->bEachCpu = !this->bEachCpu;
		this->ShowSettings();
	}

	void OnAll(Component *pSender)
	{
		this->bAll = !this->bAll;
		this->ShowList();
		this->ShowSettings();
	}

	void OnSpeed(Component *pSender)
	{
		for(int iItem = 0; iItem <= SPEED_PAUSED; iItem++)
		{
			this->iSpeed = (pSender == this->pSpeedItems[iItem]) ? iItem : this->iSpeed;
		}
		this->ShowSettings();
	}

	void OnExit(Component *pSender) { this->Close(); }

	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}


	Tasks Running;
	LineChart AllCpus;
	LineChart EachCpu[TASKS_MAX_CPUS];
	LineChart Memory;
	ListView List;
	Button Front;
	Button EndTask;
	Timer Clock;
	MainMenu Bar;
	StatusBar Status;
	MenuItem *pFrontItem;
	MenuItem *pEndItem;
	MenuItem *pEachItem;
	MenuItem *pAllItem;
	MenuItem *pSpeedItems[SPEED_COUNT + 1];
	int iCpuPanel;
	int iMemoryPanel;
	int iSpeed;
	bool bEachCpu;
	bool bAll;
	AppSettings Saved;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	TaskForm *pMain = new TaskForm(); //Too large for the stack.
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
