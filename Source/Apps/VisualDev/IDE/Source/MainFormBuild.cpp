////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_MAINFORMBUILD_CPP_
#define _VISUALDEV_MAINFORMBUILD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm, see MainForm.h: building and running, and what they print. See MainFormDebug.cpp for debugging.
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

#define BUILDER			"Apps\\VisualDev\\Compiler\\VdBuild" APPLICATION_EXTENSION
#define CONSOLE			"Apps\\Cmd" APPLICATION_EXTENSION
#define READ_SIZE		4096
#define MAX_READS		16		//In one tick, so that the form also does something else.
#define SEARCH_TIME		20		//Milliseconds in one tick.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static String Quoted(const String &Path)
{
	char sWord[PATH_ARGUMENT_SIZE] = "";
	(void)AddArgument(sWord, sizeof(sWord), Path.Text());
	return String(sWord);
}

bool MainForm::Build(const char *sOption, AFTERBUILD eAfter)
{
	if(!this->Work.IsOpen() || this->pBuild)
	{
		return false;
	}
	if(!this->SaveAll() || !this->StopApplication(true)) //The linker can not replace it while it runs.
	{
		return false;
	}
	char sBuilder[APPLICATION_MAX_PATH];
	if(!FindSystemFile(BUILDER, sBuilder))
	{
		this->ShowError("\\" BUILDER " was not found. It comes with TediOS.");
		return false;
	}
	this->bOutput = true;
	this->PlaceControls();
	this->Output.Show(OUTPUT_BUILD);
	this->Output.ClearText(OUTPUT_BUILD);
	this->iErrorLine = -1;
	this->eAfterBuild = eAfter;
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		this->Documents[uDocument]->Editor.ClearMarks(TEXTMARK_ERROR | TEXTMARK_WARNING);
	}

	this->pBuild = new PipedProcess();
	const uint uResult = this->pBuild->Start(sBuilder, (Quoted(this->Work.Path) + sOption).Text());
	if(uResult != PROCESS_EXITED)
	{
		delete this->pBuild;
		this->pBuild = NULL;
		this->ShowError(String("vdbuild ") + StartErrorText(uResult) + ".");
		return false;
	}
	this->ShowMessage("Building...");
	this->Poll.Start();
	this->UpdateState();
	return true;
}

void MainForm::ReadBuild(void)
{
	char sText[READ_SIZE + 1];
	for(int iRead = 0; iRead < MAX_READS; iRead++)
	{
		const uint uBytes = this->pBuild->Read(sText, READ_SIZE, 0);
		if(uBytes == PIPE_TIMEOUT)
		{
			return;
		}
		if(uBytes == 0 || uBytes == PIPE_ERROR)
		{
			int iExitCode = 1;
			const uint uResult = this->pBuild->Close(&iExitCode);
			delete this->pBuild;
			this->pBuild = NULL;
			this->EndBuild((uResult == PROCESS_EXITED) ? iExitCode : 1);
			return;
		}
		sText[uBytes] = '\0';
		this->Output.Append(OUTPUT_BUILD, sText);
	}
}

void MainForm::EndBuild(int iExitCode)
{
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		this->MarkErrors(this->Documents[uDocument]);
	}
	//The last line has the counts.
	String Last;
	for(int iLine = this->Output.LineCount(OUTPUT_BUILD) - 1; iLine >= 0 && Last.IsEmpty(); iLine--)
	{
		Last = this->Output.Line(OUTPUT_BUILD, iLine);
	}
	this->ShowMessage(Last.Text());
	const AFTERBUILD eAfter = this->eAfterBuild;
	this->eAfterBuild = AFTER_NOTHING;
	this->UpdateState();
	if(iExitCode == 0 && eAfter != AFTER_NOTHING)
	{
		this->Run(eAfter);
	}
}

void MainForm::OnStopBuild(Component *pSender)
{
	if(this->pBuild)
	{
		delete this->pBuild; //Ends it, and the compilers that it runs.
		this->pBuild = NULL;
		this->eAfterBuild = AFTER_NOTHING;
		this->Output.Append(OUTPUT_BUILD, "\nThe build was stopped.\n");
		this->ShowMessage("The build was stopped.");
		this->UpdateState();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Running.

bool MainForm::IsRunning(void)
{
	if(this->uConsoleId && WaitProcess(this->uConsoleId, 0, NULL) != PROCESS_RUNNING)
	{
		this->uConsoleId = 0;
	}
	return this->pApplication || this->uConsoleId;
}

//AFTER_EXECUTE runs it on its own, the others debug it: one with windows gives its text to the output then. One without gets a window with a console,
//	which stays until a key is pressed.
void MainForm::Run(AFTERBUILD eHow)
{
	const String Path = this->Work.OutputPath();
	if(this->Work.IsLibrary())
	{
		this->ShowMessage("A library can not run by itself.");
		return;
	}
	const bool bDebug = eHow != AFTER_EXECUTE;
	this->bDebugged = false;
	if(bDebug && !this->PrepareDebugger(Path, eHow))
	{
		return;
	}
	uint uResult;
	if(!IsWindowApplication(Path.Text()))
	{
		char sConsole[APPLICATION_MAX_PATH];
		if(!FindSystemFile(CONSOLE, sConsole))
		{
			this->StopDebugger();
			this->ShowError("\\" CONSOLE " was not found. It comes with TediOS.");
			return;
		}
		String Command = Quoted(Path);
		Command += this->Work.Arguments.IsEmpty() ? String() : String(" ") + this->Work.Arguments;
		uint uId = 0;
		uResult = StartApplication(sConsole, Command.Text(), &uId);
		this->uConsoleId = (uResult == PROCESS_EXITED) ? uId : 0;
	}
	else if(!bDebug)
	{
		uint uId;
		uResult = StartApplication(Path.Text(), this->Work.Arguments.Text(), &uId);
	}
	else{
		this->pApplication = new PipedProcess();
		uResult = this->pApplication->Start(Path.Text(), this->Work.Arguments.Text());
		if(uResult == PROCESS_EXITED)
		{
			this->Output.Append(OUTPUT_DEBUG, (Files::Name(Path) + " has started.\n").Text());
		}
		else{
			delete this->pApplication;
			this->pApplication = NULL;
		}
	}
	if(uResult != PROCESS_EXITED)
	{
		this->StopDebugger();
		this->ShowError(Files::Name(Path) + " " + StartErrorText(uResult) + ".");
	}
	else if(bDebug)
	{
		this->Output.Show(OUTPUT_DEBUG);
		this->HasContinued();
	}
	this->Poll.Start();
	this->UpdateState();
}

void MainForm::ReadApplication(void)
{
	char sText[READ_SIZE + 1];
	for(int iRead = 0; iRead < MAX_READS; iRead++)
	{
		const uint uBytes = this->pApplication->Read(sText, READ_SIZE, 0);
		if(uBytes == PIPE_TIMEOUT)
		{
			return;
		}
		if(uBytes == 0 || uBytes == PIPE_ERROR)
		{
			int iExitCode = 0;
			const uint uResult = this->pApplication->Close(&iExitCode);
			delete this->pApplication;
			this->pApplication = NULL;
			if(this->bDebugged)
			{
				sText[0] = '\0'; //The debugger says it.
			}
			else if(uResult == PROCESS_EXITED)
			{
				snprintf(sText, sizeof(sText), "%s has exited with code %d.\n", Files::Name(this->Work.Output).Text(), iExitCode);
			}
			else{
				snprintf(sText, sizeof(sText), "%s %s.\n", Files::Name(this->Work.Output).Text(), (uResult == PROCESS_CRASHED) ? "has crashed" : "was terminated");
			}
			this->Output.Append(OUTPUT_DEBUG, sText);
			this->UpdateState();
			return;
		}
		//The document has no text after a zero, and one can be in it.
		for(uint uByte = 0; uByte < uBytes; uByte++)
		{
			sText[uByte] = sText[uByte] ? sText[uByte] : ' ';
		}
		sText[uBytes] = '\0';
		this->Output.Append(OUTPUT_DEBUG, sText);
	}
}

bool MainForm::StopApplication(bool bAsk)
{
	if(!this->IsRunning())
	{
		return true;
	}
	//After debugging, only the window of its console is still there.
	const bool bFinished = this->bDebugged && this->uConsoleId && this->Target.State() == DEBUG_NONE;
	if(bAsk && !bFinished && MessageBox::Show(this, (Files::Name(this->Work.Output) + " is still running.\n\nStop it?").Text(), TOS_APP_NAME, MB_YESNO,
		ICON_QUESTION) != DIALOG_YES)
	{
		return false;
	}
	this->StopDebugger();
	if(this->pApplication)
	{
		delete this->pApplication; //Ends it.
		this->pApplication = NULL;
		this->Output.Append(OUTPUT_DEBUG, (Files::Name(this->Work.Output) + " was stopped.\n").Text());
	}
	if(this->IsRunning())
	{
		(void)KillProcess(this->uConsoleId);
		(void)WaitProcess(this->uConsoleId, 1000, NULL);
		this->uConsoleId = 0;
	}
	this->UpdateState();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MainForm::OnTimer(Component *pSender)
{
	if(this->pBuild)
	{
		this->ReadBuild();
	}
	if(this->pApplication)
	{
		this->ReadApplication();
	}
	this->PollDebugger();
	if(this->Search.IsRunning())
	{
		String Found;
		const bool bMore = this->Search.Step(SEARCH_TIME, &Found);
		if(!Found.IsEmpty())
		{
			this->Output.Append(OUTPUT_FIND, Found.Text());
		}
		if(!bMore)
		{
			char sText[96];
			snprintf(sText, sizeof(sText), "%u line(s) in %u file(s), %u file(s) were searched.\n", this->Search.Matches(), this->Search.MatchingFiles(),
				this->Search.SearchedFiles());
			this->Output.Append(OUTPUT_FIND, sText);
		}
	}
	const bool bConsole = this->uConsoleId != 0;
	if(bConsole && !this->IsRunning())
	{
		this->UpdateState();
	}
	if(!this->pBuild && !this->pApplication && !this->uConsoleId && !this->Search.IsRunning() && this->Target.State() == DEBUG_NONE)
	{
		this->Poll.Stop();
	}
}

void MainForm::OnBuildMenu(Component *pSender)
{
	this->UpdateState();
}

void MainForm::OnCompile(Component *pSender)
{
	if(this->Current())
	{
		(void)this->Build((String(" /compile ") + Quoted(this->Current()->Path())).Text(), AFTER_NOTHING);
	}
}

void MainForm::OnBuild(Component *pSender)
{
	(void)this->Build("", AFTER_NOTHING);
}

void MainForm::OnRebuild(Component *pSender)
{
	(void)this->Build(" /rebuild", AFTER_NOTHING);
}

void MainForm::OnClean(Component *pSender)
{
	(void)this->Build(" /clean", AFTER_NOTHING);
}

void MainForm::OnExecute(Component *pSender)
{
	(void)this->Build("", AFTER_EXECUTE);
}

void MainForm::OnStop(Component *pSender)
{
	(void)this->StopApplication(false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Errors.

void MainForm::MarkErrors(Document *pDocument)
{
	pDocument->Editor.ClearMarks(TEXTMARK_ERROR | TEXTMARK_WARNING);
	if(!this->Work.IsOpen() || pDocument->Path().IsEmpty())
	{
		return;
	}
	for(int iLine = 0; iLine < this->Output.LineCount(OUTPUT_BUILD); iLine++)
	{
		OUTPUTPLACE Place;
		if(OutputPane::FindPlace(this->Output.Line(OUTPUT_BUILD, iLine), &Place) && (Place.bError || Place.bWarning)
			&& Place.iLine <= pDocument->Editor.Document()->LineCount() && this->Work.FullPath(Place.Path).IsSameName(pDocument->Path().Text()))
		{
			pDocument->Editor.SetMark(Place.iLine - 1, pDocument->Editor.Mark(Place.iLine - 1) | (Place.bError ? TEXTMARK_ERROR : TEXTMARK_WARNING));
		}
	}
}

//In the output that is displayed: errors and warnings of the build, or the lines that were found.
bool MainForm::GoToError(int iStep)
{
	const OUTPUTTAB eTab = (this->Output.Current() == OUTPUT_FIND) ? OUTPUT_FIND : OUTPUT_BUILD;
	const int iCount = this->Output.LineCount(eTab);
	int iLine = this->iErrorLine;
	for(int iLook = 0; iLook < iCount; iLook++)
	{
		iLine = (iLine < 0 && iStep < 0) ? iCount - 1 : (iLine + iStep + iCount) % iCount;
		OUTPUTPLACE Place;
		if(OutputPane::FindPlace(this->Output.Line(eTab, iLine), &Place) && (eTab == OUTPUT_FIND || Place.bError || Place.bWarning))
		{
			this->iErrorLine = iLine;
			this->Output.Show(eTab);
			this->Output.SelectLine(eTab, iLine);
			this->ShowMessage(this->Output.Line(eTab, iLine).Text());
			this->GoTo(this->Work.IsOpen() ? this->Work.FullPath(Place.Path) : Place.Path, Place.iLine, Place.iColumn);
			return true;
		}
	}
	this->ShowMessage("There are no errors.");
	return false;
}

void MainForm::OnNextError(Component *pSender)
{
	(void)this->GoToError(1);
}

void MainForm::OnPreviousError(Component *pSender)
{
	(void)this->GoToError(-1);
}

void MainForm::OnOutputLine(Component *pSender)
{
	const OUTPUTTAB eTab = this->Output.Current();
	const int iLine = this->Output.View(eTab)->CursorPosition().iLine;
	OUTPUTPLACE Place;
	if(OutputPane::FindPlace(this->Output.Line(eTab, iLine), &Place))
	{
		this->iErrorLine = iLine;
		this->Output.SelectLine(eTab, iLine);
		this->GoTo(this->Work.IsOpen() ? this->Work.FullPath(Place.Path) : Place.Path, Place.iLine, Place.iColumn);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
