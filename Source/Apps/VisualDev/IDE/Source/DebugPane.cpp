////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_DEBUGPANE_CPP_
#define _VISUALDEV_DEBUGPANE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    DebugPane, see DebugPane.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"

#include "../../../ApplicationBuilder/Source/Files.h"
#include "DebugPane.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

DebugPane::DebugPane(Debugger *pTarget)
{
	static const char * const gNames[DEBUGTAB_COUNT] = { "Variables", "Watch", "Call Stack", "Threads" };
	this->pTarget = pTarget;
	this->uFrame = 0;
	this->uThread = 0;
	this->pPages[DEBUGTAB_VARIABLES] = &this->Variables;
	this->pPages[DEBUGTAB_WATCH] = &this->Watch;
	this->pPages[DEBUGTAB_CALLS] = &this->Calls;
	this->pPages[DEBUGTAB_THREADS] = &this->Threads;
	this->Tabs.SetTabStop(false);
	this->Add(&this->Tabs);
	for(int iTab = 0; iTab < DEBUGTAB_COUNT; iTab++)
	{
		(void)this->Tabs.Add(gNames[iTab]);
		this->pPages[iTab]->SetVisible(iTab == 0);
		this->Add(this->pPages[iTab]);
	}
	this->Tabs.SelectedIndexChanged.Add(this, &DebugPane::OnTab);

	this->Watch.SetEditable(0, true);
	this->Variables.ValueChanged.Add(this, &DebugPane::OnValueChanged);
	this->Watch.ValueChanged.Add(this, &DebugPane::OnValueChanged);
	this->Watch.NameChanged.Add(this, &DebugPane::OnWatchName);
	this->Watch.RemovePressed.Add(this, &DebugPane::OnWatchRemoved);
	this->Calls.AddColumn("Function", 0);
	this->Calls.AddColumn("Source", 150);
	this->Calls.AddColumn("Library", 90);
	this->Calls.RowActivated.Add(this, &DebugPane::OnCall);
	this->Threads.AddColumn("Thread", 70);
	this->Threads.AddColumn("Function", 0);
	this->Threads.AddColumn("Source", 150);
	this->Threads.RowActivated.Add(this, &DebugPane::OnThread);
	this->ShowWatches();
}

void DebugPane::OnResize(void)
{
	Control::OnResize();
	this->Tabs.SetBounds(0, 0, this->Width(), TABSTRIP_HEIGHT);
	for(int iTab = 0; iTab < DEBUGTAB_COUNT; iTab++)
	{
		this->pPages[iTab]->SetBounds(0, TABSTRIP_HEIGHT, this->Width(), this->Height() - TABSTRIP_HEIGHT);
	}
}

void DebugPane::OnTab(Component *pSender)
{
	for(int iTab = 0; iTab < DEBUGTAB_COUNT; iTab++)
	{
		this->pPages[iTab]->SetVisible(iTab == this->Tabs.SelectedIndex());
	}
}

const STACKFRAME *DebugPane::Frame(void)
{
	return (this->uFrame < this->Stack.Count()) ? &this->Stack[this->uFrame] : NULL;
}

//"Main.cpp, line 12".
static String PlaceOf(const STACKFRAME &Frame)
{
	if(Frame.Path.IsEmpty())
	{
		return String();
	}
	char sLine[24];
	snprintf(sLine, sizeof(sLine), ", line %u", Frame.uLine);
	return Files::Name(Frame.Path) + sLine;
}

//The first function that has a source which is there: the thread can be in the C++ library, or in one without debug information.
static uint FirstWithSource(const List<STACKFRAME> &Stack)
{
	SYSFILEINFO Info;
	for(uint uFrame = 0; uFrame < Stack.Count(); uFrame++)
	{
		if(!Stack[uFrame].Path.IsEmpty() && !Stack[uFrame].bSystem && FileSystem::GetFileInfo(Stack[uFrame].Path.Text(), &Info))
		{
			return uFrame;
		}
	}
	return 0;
}

void DebugPane::ShowThread(uint uThread)
{
	this->uThread = uThread;
	this->Variables.SetFrame(this->pTarget, NULL); //They are of the old list.
	this->Watch.SetFrame(this->pTarget, NULL);
	this->Stack = this->pTarget->CallStack(uThread);
	this->Calls.Clear();
	for(uint uCall = 0; uCall < this->Stack.Count(); uCall++)
	{
		const STACKFRAME &Frame = this->Stack[uCall];
		const int iRow = this->Calls.InsertRow(uCall, 0, NULL);
		this->Calls.SetCell(iRow, 0, Frame.Function.Text());
		this->Calls.SetCell(iRow, 1, PlaceOf(Frame).Text());
		this->Calls.SetCell(iRow, 2, Frame.Module.Text());
	}
	this->Calls.SetEnabled(true);
	this->Threads.SetEnabled(true);
	this->ShowThreads();
	this->ShowFrame(FirstWithSource(this->Stack));
}

void DebugPane::ShowThreads(void)
{
	this->Threads.Clear();
	const List<DEBUGTHREAD> Found = this->pTarget->Threads();
	for(uint uFound = 0; uFound < Found.Count(); uFound++)
	{
		const List<STACKFRAME> Calls = this->pTarget->CallStack(Found[uFound].uId);
		const uint uOwn = FirstWithSource(Calls);
		char sId[24];
		snprintf(sId, sizeof(sId), "%u", Found[uFound].uId);
		const int iRow = this->Threads.InsertRow(uFound, 0, (void *)(ui64)Found[uFound].uId);
		this->Threads.SetCell(iRow, 0, sId);
		this->Threads.SetCell(iRow, 1, (uOwn < Calls.Count()) ? Calls[uOwn].Function.Text() : "");
		this->Threads.SetCell(iRow, 2, (uOwn < Calls.Count()) ? PlaceOf(Calls[uOwn]).Text() : "");
		if(Found[uFound].uId == this->uThread)
		{
			this->Threads.SetSelectedRow(iRow);
		}
	}
}

void DebugPane::ShowFrame(uint uFrame)
{
	this->uFrame = uFrame;
	this->Calls.SetSelectedRow(uFrame);
	this->Variables.SetFrame(this->pTarget, this->Frame());
	this->Watch.SetFrame(this->pTarget, this->Frame());
	this->Refresh();
}

void DebugPane::Refresh(void)
{
	this->Variables.ShowLocals();
	this->ShowWatches();
}

void DebugPane::ShowRunning(void)
{
	this->Stack.Clear();
	this->uFrame = 0;
	this->Variables.SetFrame(this->pTarget, NULL);
	this->Watch.SetFrame(this->pTarget, NULL);
	this->Calls.SetEnabled(false);
	this->Threads.SetEnabled(false);
}

void DebugPane::Forget(void)
{
	this->ShowRunning();
	this->Variables.Forget();
	this->Watch.Forget();
	this->Calls.Clear();
	this->Threads.Clear();
	this->ShowWatches();
}

EditTarget *DebugPane::Editor(void)
{
	return this->Variables.Editor() ? this->Variables.Editor() : this->Watch.Editor();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The expressions.

void DebugPane::ShowWatches(void)
{
	this->Watch.ShowExpressions(this->Expressions, true);
}

void DebugPane::SetWatches(const List<String> &Expressions)
{
	this->Expressions = Expressions;
	this->ShowWatches();
}

void DebugPane::AddWatch(const String &Expression)
{
	if(!Expression.IsEmpty())
	{
		this->Expressions.Add(Expression);
		this->ShowWatches();
	}
}

//The last row is for a new one. An empty name removes it.
void DebugPane::ReplaceWatch(int iRow, const String &New)
{
	if(this->Watch.RowLevel(iRow) != 0)
	{
		return; //The name of a member.
	}
	uint uChanged = 0;
	for(int iBefore = 0; iBefore < iRow; iBefore++)
	{
		uChanged += (this->Watch.RowLevel(iBefore) == 0) ? 1 : 0;
	}
	List<String> All;
	for(uint uExpression = 0; uExpression <= this->Expressions.Count(); uExpression++)
	{
		const String Text = (uExpression == uChanged) ? New : (uExpression < this->Expressions.Count()) ? this->Expressions[uExpression] : String();
		if(!Text.IsEmpty())
		{
			All.Add(Text);
		}
	}
	this->SetWatches(All);
}

void DebugPane::OnWatchName(Component *pSender)
{
	this->ReplaceWatch(this->Watch.EditedRow(), this->Watch.EditedText());
}

void DebugPane::OnWatchRemoved(Component *pSender)
{
	this->ReplaceWatch(this->Watch.SelectedRow(), "");
}

void DebugPane::OnValueChanged(Component *pSender)
{
	this->Refresh();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DebugPane::OnCall(Component *pSender)
{
	if(this->Calls.SelectedRow() >= 0 && this->Stack.Count())
	{
		this->ShowFrame(this->Calls.SelectedRow());
		this->FrameChosen.Raise(this);
	}
}

void DebugPane::OnThread(Component *pSender)
{
	if(this->Threads.SelectedRow() >= 0 && this->Stack.Count())
	{
		this->ShowThread((uint)(ui64)this->Threads.RowTag(this->Threads.SelectedRow()));
		this->FrameChosen.Raise(this);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
