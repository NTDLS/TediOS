////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_MAINFORMDEBUG_CPP_
#define _VISUALDEV_MAINFORMDEBUG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm, see MainForm.h: debugging. The work is done by Debugger, in the directory "Debugger". Here are its keys, its marks in the editors, and what
        happens when the application stops.

    The breakpoints of an open file are the marks in its editor, so they move with the lines when the file is changed. The debugger gets them from there.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"
#include "../../../../Common/Application/API.h"

#include "../../../ApplicationBuilder/Source/Files.h"
#include "MainForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PLACE_MARKS		(TEXTMARK_CURRENT | TEXTMARK_CALLER)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Starting and stopping.

//What F5, F10, F11 and Ctrl+F10 do: it goes on, or it is built and started.
void MainForm::Debug(AFTERBUILD eStart, DEBUGOPERATION eOperation)
{
	if(this->Target.State() == DEBUG_NONE)
	{
		(void)this->Build("", eStart);
		return;
	}
	if(this->Target.State() != DEBUG_STOPPED)
	{
		return;
	}
	if(eStart == AFTER_CURSOR)
	{
		Document *pDocument = this->Current();
		if(!pDocument || !this->Target.RunTo(pDocument->Path().Text(), pDocument->Editor.CursorPosition().iLine + 1))
		{
			this->ShowMessage("There is no code at the cursor.");
			return;
		}
	}
	else{
		this->Target.Continue(eOperation);
	}
	this->HasContinued();
}

//Before the application is started: it finds the debugger waiting. False if it can not be debugged.
bool MainForm::PrepareDebugger(const String &Path, AFTERBUILD eStart)
{
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		this->ReadBreakpoints(this->Documents[uDocument]);
	}
	this->Output.ClearText(OUTPUT_DEBUG);
	if(!this->Target.Start(Path.Text(), (eStart == AFTER_STEP) ? DEBUG_STEP_INTO : DEBUG_GO))
	{
		this->ShowError("Too many applications are debugged already.");
		return false;
	}
	if(eStart == AFTER_CURSOR && this->Current())
	{
		(void)this->Target.RunTo(this->Current()->Path().Text(), this->Current()->Editor.CursorPosition().iLine + 1);
	}
	if(this->Work.eOptimize != OPTIMIZE_NONE)
	{
		this->Output.Append(OUTPUT_DEBUG, "The project is optimized: steps can jump, and some variables have no value. For debugging, set \"Optimize\" to \"none\" in "
			"the project settings.\n");
	}
	this->bDebugged = true;
	return true;
}

//After a step or "Go". Most steps are done at once, and nothing flickers then.
void MainForm::HasContinued(void)
{
	(void)this->Target.Poll();
	this->ShowDebugState();
}

//When the state of the debugger is another one, or it has stopped at another place.
void MainForm::ShowDebugState(void)
{
	const String Messages = this->Target.TakeMessages();
	if(!Messages.IsEmpty())
	{
		this->Output.Append(OUTPUT_DEBUG, Messages.Text());
	}
	if(this->Target.HaveLinesMoved())
	{
		for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
		{
			this->ShowBreakpoints(this->Documents[uDocument]);
		}
	}
	const bool bDebugging = this->Target.State() != DEBUG_NONE;
	if(bDebugging != this->bValues)
	{
		this->bValues = bDebugging;
		this->PlaceControls();
	}
	if(this->Target.State() == DEBUG_STOPPED)
	{
		this->Values.ShowThread(this->Target.Thread());
		this->Activate();
		this->ShowPlace();
		this->ShowMessage(this->Target.Reason().Text());
		this->UpdateState();
		if(this->Target.HasCrashed() && !this->bBusy)
		{
			this->bBusy = true;
			MessageBox::Show(this, (this->Target.Reason() + "\n\nThe line with the arrow did that. When it continues, it is terminated.").Text(),
				Files::Name(this->Work.Output).Text(), MB_OK, ICON_ERROR);
			this->bBusy = false;
		}
		return;
	}
	this->ClearPlace();
	if(bDebugging)
	{
		this->Values.ShowRunning();
		this->ShowMessage("Running...");
	}
	else{
		this->Values.Forget();
		this->ShowMessage("");
	}
	this->UpdateState();
}

//Terminates it.
void MainForm::StopDebugger(void)
{
	if(this->Target.State() != DEBUG_NONE)
	{
		this->Target.Stop();
		this->ShowDebugState();
	}
}

void MainForm::PollDebugger(void)
{
	if(this->Target.State() == DEBUG_NONE)
	{
		return;
	}
	if(this->Target.Poll())
	{
		this->ShowDebugState();
	}
	else if(this->Target.State() == DEBUG_STARTING && !this->IsRunning())
	{
		this->StopDebugger(); //It could not be started, or its window was closed before.
	}
	else{
		const String Messages = this->Target.TakeMessages();
		if(!Messages.IsEmpty())
		{
			this->Output.Append(OUTPUT_DEBUG, Messages.Text());
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The place where it has stopped.

void MainForm::ClearPlace(void)
{
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		this->Documents[uDocument]->Editor.ClearMarks(PLACE_MARKS);
	}
}

//Goes to the line of the function that the pane displays.
void MainForm::ShowPlace(void)
{
	this->ClearPlace();
	const STACKFRAME *pFrame = this->Values.Frame();
	SYSFILEINFO Info;
	if(!pFrame || pFrame->Path.IsEmpty() || !FileSystem::GetFileInfo(pFrame->Path.Text(), &Info))
	{
		this->ShowMessage((String("There is no source for ") + (pFrame ? pFrame->Function : String("this place")) + ".").Text());
		return;
	}
	Document *pDocument = this->OpenDocument(pFrame->Path);
	if(pDocument)
	{
		const int iLine = pFrame->uLine - 1;
		if(pDocument->Editor.IsLineVisible(pFrame->uLine))
		{
			TEXTPOS Place;
			Place.iLine = iLine;
			Place.iColumn = 0;
			pDocument->Editor.Select(Place, Place); //The text does not jump at each step.
		}
		else{
			pDocument->Editor.GoToLine(pFrame->uLine);
		}
		pDocument->Editor.SetMark(iLine, pDocument->Editor.Mark(iLine) | (this->Values.FrameIndex() ? TEXTMARK_CALLER : TEXTMARK_CURRENT));
	}
}

void MainForm::OnFrameChosen(Component *pSender)
{
	this->ShowMessage("");
	this->ShowPlace();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Breakpoints.

//From the marks of the editor to the debugger.
void MainForm::ReadBreakpoints(Document *pDocument)
{
	if(pDocument->Path().IsEmpty())
	{
		return;
	}
	List<uint> Lines;
	for(int iLine = 0; iLine < pDocument->Editor.Document()->LineCount(); iLine++)
	{
		if(pDocument->Editor.Mark(iLine) & TEXTMARK_BREAKPOINT)
		{
			Lines.Add((uint)iLine + 1);
		}
	}
	this->Target.SetBreakpoints(pDocument->Path().Text(), Lines);
}

//And back.
void MainForm::ShowBreakpoints(Document *pDocument)
{
	pDocument->Editor.ClearMarks(TEXTMARK_BREAKPOINT);
	for(uint uBreakpoint = 0; uBreakpoint < this->Target.BreakpointCount(); uBreakpoint++)
	{
		const BREAKPOINT &Breakpoint = this->Target.BreakpointAt(uBreakpoint);
		if(Breakpoint.Path.IsSameName(pDocument->Path().Text()))
		{
			pDocument->Editor.SetMark(Breakpoint.uLine - 1, pDocument->Editor.Mark(Breakpoint.uLine - 1) | TEXTMARK_BREAKPOINT);
		}
	}
}

//The file has another name now.
void MainForm::MoveBreakpoints(const String &From, const String &To)
{
	List<uint> Lines;
	for(uint uBreakpoint = 0; uBreakpoint < this->Target.BreakpointCount(); uBreakpoint++)
	{
		const BREAKPOINT &Breakpoint = this->Target.BreakpointAt(uBreakpoint);
		if(Breakpoint.Path.IsSameName(From.Text()))
		{
			Lines.Add(Breakpoint.uLine);
		}
	}
	this->Target.SetBreakpoints(From.Text(), List<uint>());
	this->Target.SetBreakpoints(To.Text(), Lines);
}

void MainForm::ToggleBreakpoint(int iLine)
{
	Document *pDocument = this->Current();
	if(!pDocument || pDocument->Path().IsEmpty())
	{
		this->ShowMessage("Save the file first: a breakpoint needs its name.");
		return;
	}
	pDocument->Editor.SetMark(iLine, pDocument->Editor.Mark(iLine) ^ TEXTMARK_BREAKPOINT);
	this->ReadBreakpoints(pDocument);
	if(this->Target.HaveLinesMoved())
	{
		this->ShowBreakpoints(pDocument); //It is at the next line with code.
	}
}

void MainForm::OnBreakpoint(Component *pSender)
{
	if(this->Current())
	{
		this->ToggleBreakpoint(this->Current()->Editor.CursorPosition().iLine);
	}
}

//A click at the left of a line.
void MainForm::OnMarkClicked(Component *pSender)
{
	if(this->Current())
	{
		this->ToggleBreakpoint(this->Current()->Editor.ClickedLine());
	}
}

void MainForm::OnClearBreakpoints(Component *pSender)
{
	this->Target.RemoveBreakpoints();
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		this->Documents[uDocument]->Editor.ClearMarks(TEXTMARK_BREAKPOINT);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The menu.

void MainForm::OnGo(Component *pSender)
{
	this->Debug(AFTER_GO, DEBUG_GO);
}

void MainForm::OnStepInto(Component *pSender)
{
	this->Debug(AFTER_STEP, DEBUG_STEP_INTO);
}

void MainForm::OnStepOver(Component *pSender)
{
	this->Debug(AFTER_STEP, DEBUG_STEP_OVER);
}

void MainForm::OnStepOut(Component *pSender)
{
	if(this->Target.State() == DEBUG_STOPPED)
	{
		this->Debug(AFTER_STEP, DEBUG_STEP_OUT);
	}
}

void MainForm::OnRunToCursor(Component *pSender)
{
	if(this->Current())
	{
		this->Debug(AFTER_CURSOR, DEBUG_GO);
	}
}

void MainForm::OnBreak(Component *pSender)
{
	if(this->Target.State() == DEBUG_RUNNING)
	{
		this->Target.Break();
	}
}

void MainForm::OnRestart(Component *pSender)
{
	if(this->StopApplication(false))
	{
		(void)this->Build("", AFTER_GO);
	}
}

void MainForm::OnShowPlace(Component *pSender)
{
	if(this->Target.State() == DEBUG_STOPPED)
	{
		this->Values.ShowThread(this->Target.Thread());
		this->ShowPlace();
	}
}

void MainForm::OnQuickWatch(Component *pSender)
{
	if(this->Target.State() != DEBUG_STOPPED || !this->Values.Frame())
	{
		return;
	}
	QuickWatchForm Form(this->Current() ? this->Current()->Editor.ExpressionAtCursor() : String(), &this->Target, this->Values.Frame());
	const int iResult = Form.ShowDialog(this);
	this->Values.Refresh(); //It can have changed something.
	if(iResult == DIALOG_OK)
	{
		this->Values.AddWatch(Form.ToAdd());
		this->Values.Show(DEBUGTAB_WATCH);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
