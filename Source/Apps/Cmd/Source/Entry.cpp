////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CMD_ENTRY_CPP_
#define _CMD_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Cmd: the command line in a window of the desktop. It is the shell itself, on a console that a ConsoleView shows, so
        everything works as it does without a desktop: its commands, PATH, and the programs that it starts. "Exit"
        closes the window, and closing the window ends the shell and what it runs.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHELL_NAME		"SHELL"
#define SHELL_ARGUMENTS	"NOSTARTUP"		//See CommandShell.h of the shell.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CmdForm : public Form {
public:
	CmdForm(void)
	{
		this->SetText("Cmd");
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->View.Ended.Add(this, &CmdForm::OnEnded);
		this->Add(&this->View);
	}

	//False, with a message, if the shell could not start.
	bool Start(void)
	{
		char sPath[PROGRAM_MAX_PATH];
		const uint uResult = FindProgram(SHELL_NAME, sPath) ? this->View.Start(sPath, SHELL_ARGUMENTS) : (uint)PROGRAM_FILE_ERROR;
		if(uResult != PROGRAM_EXITED)
		{
			MessageBox::Show(NULL, (uResult == PROGRAM_NO_MEMORY) ? "There is not enough memory."
				: "The shell, " SHELL_NAME PROGRAM_EXTENSION ", could not be started. Is it in PATH?", "Cmd", MB_OK, ICON_ERROR);
			return false;
		}
		this->SetClientSize(this->View.FullWidth(), this->View.FullHeight());
		this->SetMinimumSize(240, 120);
		this->View.SetBounds(0, 0, this->ClientWidth(), this->ClientHeight());
		this->View.Focus();
		return true;
	}

protected:
	virtual void OnConsoleChanged(uint uProgramId)
	{
		this->View.ConsoleChanged(uProgramId);
	}

	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		if(pKey->uKey == KEY_RETURN && !this->View.IsRunning())
		{
			this->Close();
			return true;
		}
		return Form::OnKeyDown(pKey);
	}

private:
	void OnEnded(Component *pSender)
	{
		if(this->View.Result() == PROGRAM_EXITED)
		{
			this->Close(); //"Exit"
		}
		else{
			this->SetText("Cmd - the shell has ended, Enter closes"); //Its text says why.
		}
	}

	ConsoleView View;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ProgramMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not on a desktop.
	}
	Application::SetExitOnCtrlC(false); //It is for the program in the window.
	CmdForm Main;
	return Main.Start() ? Application::Run(&Main) : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
