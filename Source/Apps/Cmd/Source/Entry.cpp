////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CMD_ENTRY_CPP_
#define _CMD_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Cmd: the command line in a window of the desktop. It is the shell itself, on a console that a ConsoleView displays, so
        everything works as it does without a desktop: its commands, PATH, and the applications that it starts. "Exit"
        closes the window, and closing the window ends the shell and what it runs.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHELL_NAME		"SHELL"
#define SHELL_ARGUMENTS	"NOSTARTUP"		//See CommandShell.h of the shell.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CmdForm : public Form {
public:
	CmdForm(void)
	{
		this->SetText("Cmd");
		//No "&" in the name: Alt and a letter are for the application in the window.
		this->Bar.Add("Help")->Add("&About " TOS_APP_NAME, this, &CmdForm::OnAbout);
		this->SetMainMenu(&this->Bar);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->View.Ended.Add(this, &CmdForm::OnEnded);
		this->Add(&this->View);
	}

	//False, with a message, if the shell could not start.
	bool Start(void)
	{
		char sPath[APPLICATION_MAX_PATH];
		const uint uResult = FindApplication(SHELL_NAME, sPath) ? this->View.Start(sPath, SHELL_ARGUMENTS) : (uint)PROCESS_FILE_ERROR;
		if(uResult != PROCESS_EXITED)
		{
			MessageBox::Show(NULL, (uResult == PROCESS_NO_MEMORY) ? "There is not enough memory."
				: "The shell, " SHELL_NAME APPLICATION_EXTENSION ", could not be started. Is it in PATH?", "Cmd", MB_OK, ICON_ERROR);
			return false;
		}
		this->SetClientSize(this->View.FullWidth(), MAINMENU_HEIGHT + this->View.FullHeight());
		this->SetMinimumSize(240, 120);
		this->View.SetBounds(0, MAINMENU_HEIGHT, this->ClientWidth(), this->ClientHeight() - MAINMENU_HEIGHT);
		this->View.Focus();
		return true;
	}

protected:
	virtual void OnConsoleChanged(uint uProcessId)
	{
		this->View.ConsoleChanged(uProcessId);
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
	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	void OnEnded(Component *pSender)
	{
		if(this->View.Result() == PROCESS_EXITED)
		{
			this->Close(); //"Exit"
		}
		else{
			this->SetText("Cmd - the shell has exited, Enter closes"); //Its text says why.
		}
	}

	MainMenu Bar;
	ConsoleView View;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not on a desktop.
	}
	Application::SetExitOnCtrlC(false); //It is for the application in the window.
	CmdForm Main;
	return Main.Start() ? Application::Run(&Main) : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
