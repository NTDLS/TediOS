////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CMD_ENTRY_CPP_
#define _CMD_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Cmd: the command line in a window of the desktop. It is the shell itself, on a console that a ConsoleView displays, so
        everything works as it does without a desktop: its commands, PATH, and the applications that it starts. "Exit"
        closes the window, and closing the window ends the shell and what it runs.

        cmd                 The prompt.
        cmd <command>       Only runs this command. The window stays until a key is pressed, so its text can be read.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHELL_NAME		"SHELL"
#define SCREEN_COLUMNS	100				//Of the shell, whatever the size of the first console is.
#define SCREEN_LINES	30
#define WINDOW_BORDERS	60				//Pixels, more than the title, the borders and the scroll bar need.
#define SHELL_ARGUMENTS	"NOSTARTUP"		//See CommandShell.h of the shell.
#define SHELL_COMMAND	"/C "

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CmdForm : public Form {
public:
	CmdForm(void)
	{
		this->SetText("Cmd");
		ContextMenu *pEdit = this->Bar.Add("Edit");
		pEdit->Opening.Add(this, &CmdForm::OnEditOpening);
		this->pCopyItem = pEdit->Add("&Copy", this, &CmdForm::OnCopy);
		this->pPasteItem = pEdit->Add("&Paste", this, &CmdForm::OnPaste);
		pEdit->AddSeparator();
		pEdit->Add("Select &all", this, &CmdForm::OnSelectAll);
		//No "&" in the names: Alt and a letter are for the application in the window.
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
		//As large as SCREEN_COLUMNS and SCREEN_LINES, or as the desktop has room for.
		const Rect rWork = Application::WorkArea();
		const int iColumns = (rWork.iWidth - WINDOW_BORDERS) / CHAR_WIDTH;
		const int iLines = (rWork.iHeight - MAINMENU_HEIGHT - WINDOW_BORDERS) / LINE_HEIGHT;
		this->View.SetScreenSize((iColumns < SCREEN_COLUMNS) ? iColumns : SCREEN_COLUMNS, (iLines < SCREEN_LINES) ? iLines : SCREEN_LINES);
		const char *sCommand = GetArguments();
		this->bCommand = sCommand[0] != '\0';
		char *sArguments = (char *)malloc(strlen(sCommand) + sizeof(SHELL_ARGUMENTS) + sizeof(SHELL_COMMAND));
		if(sArguments)
		{
			strcpy(sArguments, this->bCommand ? SHELL_COMMAND : SHELL_ARGUMENTS);
			strcat(sArguments, sCommand);
		}
		if(this->bCommand)
		{
			this->SetText(sCommand);
		}
		const uint uResult = !sArguments ? (uint)PROCESS_NO_MEMORY : FindApplication(SHELL_NAME, sPath) ? this->View.Start(sPath, sArguments)
			: (uint)PROCESS_FILE_ERROR;
		free(sArguments);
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
		if((pKey->uKey == KEY_RETURN || this->bCommand) && !this->View.IsRunning())
		{
			this->Close();
			return true;
		}
		return Form::OnKeyDown(pKey);
	}

private:
	void OnEditOpening(Component *pSender)
	{
		this->pCopyItem->SetEnabled(this->View.CanCopy());
		this->pPasteItem->SetEnabled(this->View.CanPaste());
	}
	void OnCopy(Component *pSender) { this->View.Copy(); }
	void OnPaste(Component *pSender) { this->View.Paste(); }
	void OnSelectAll(Component *pSender) { this->View.SelectAll(); }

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
		if(this->bCommand)
		{
			//The shell exits with the code of what it ran.
			char sText[64];
			snprintf(sText, sizeof(sText), "Finished with code %d - press any key to close", this->View.ExitCode());
			this->SetText((this->View.Result() == PROCESS_EXITED) ? sText : "Finished - press any key to close");
		}
		else if(this->View.Result() == PROCESS_EXITED)
		{
			this->Close(); //"Exit"
		}
		else{
			this->SetText("Cmd - the shell has exited, Enter closes"); //Its text says why.
		}
	}

	bool bCommand;			//It was started to run one.
	MainMenu Bar;
	ConsoleView View;
	MenuItem *pCopyItem;
	MenuItem *pPasteItem;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not on a desktop.
	}
	CmdForm Main;
	return Main.Start() ? Application::Run(&Main) : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
