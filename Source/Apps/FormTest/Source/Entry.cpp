////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMTEST_ENTRY_CPP_
#define _FORMTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests the Forms library: a form with labels, text boxes, buttons, a timer and a context menu, and a second form.
        "All controls" opens a form with the other controls and the dialogs, see Controls.h, and "Pictures" one with
        pictures, see Pictures.h: "formtest C:\Pics\Logo.png" opens it with that file. "Run another" starts one
        more FORMTEST on the same desktop. What happens is printed, which also puts it in the
        serial log.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "Controls.h"
#include "Pictures.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SecondForm : public Form {
public:
	SecondForm(void)
	{
		this->SetText("Second form");
		this->SetBorderStyle(FORMBORDER_FIXED);
		this->SetCanMaximize(false);
		this->SetClientSize(300, 120);

		this->Prompt.SetText("A password, displayed as stars:");
		this->Prompt.SetLocation(12, 12);
		this->Password.SetBounds(12, 36, 276, 24);
		this->Password.SetPasswordChar('*');
		this->Ok.SetText("OK");
		this->Ok.SetLocation(200, 82);
		this->Ok.Click.Add(this, &SecondForm::OnOk);

		this->Add(&this->Prompt);
		this->Add(&this->Password);
		this->Add(&this->Ok);
		this->SetAcceptButton(&this->Ok);
		this->SetCancelButton(&this->Ok);
	}

private:
	void OnOk(Component *pSender)
	{
		printf("FormTest %u: the password has %u characters\n", GetProcessId(), strlen(this->Password.Text()));
		this->Close();
	}

	Label Prompt;
	TextBox Password;
	Button Ok;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MainForm : public Form {
public:
	MainForm(void)
	{
		char sTitle[64];
		snprintf(sTitle, sizeof(sTitle), "Forms test, process %u", GetProcessId());
		this->SetText(sTitle);
		this->SetSize(460, 320);
		this->SetMinimumSize(320, 240);
		this->uClicks = 0;
		this->uSeconds = 0;

		this->NameLabel.SetText("Your name:");
		this->NameLabel.SetLocation(12, 16);
		this->Name.SetBounds(100, 12, 236, 24);
		this->Name.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);
		this->Greet.SetText("Greet");
		this->Greet.SetBounds(344, 11, 96, 26);
		this->Greet.SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
		this->Greet.Click.Add(this, &MainForm::OnGreet);
		this->Greeting.SetText("Type your name and press Enter.");
		this->Greeting.SetLocation(12, 50);

		this->Count.SetText("Clicked 0 times");
		this->Count.SetBounds(12, 80, 160, 26);
		this->Count.Click.Add(this, &MainForm::OnCount);
		this->Second.SetText("Second form");
		this->Second.SetBounds(180, 80, 120, 26);
		this->Second.Click.Add(this, &MainForm::OnSecond);
		this->Another.SetText("Run another");
		this->Another.SetBounds(308, 80, 120, 26);
		this->Another.Click.Add(this, &MainForm::OnAnother);

		this->ShowControls.SetText("All controls");
		this->ShowControls.SetBounds(308, 120, 120, 26);
		this->ShowControls.Click.Add(this, &MainForm::OnShowControls);
		this->ShowPictures.SetText("Pictures");
		this->ShowPictures.SetBounds(308, 160, 120, 26);
		this->ShowPictures.Click.Add(this, &MainForm::OnShowPictures);
		this->bStarted = false;

		this->Clock.SetText("Running for 0 seconds.");
		this->Clock.SetLocation(12, 124);
		this->Size.SetLocation(12, 146);
		this->Hint.SetText("Right click for a menu. Drag the frame to resize.");
		this->Hint.SetAnchor(ANCHOR_LEFT | ANCHOR_BOTTOM);
		this->Hint.SetLocation(12, 214);
		this->Quit.SetText("Close");
		this->Quit.SetBounds(344, 244, 96, 26);
		this->Quit.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Quit.Click.Add(this, &MainForm::OnQuit);

		this->Add(&this->NameLabel);
		this->Add(&this->Name);
		this->Add(&this->Greet);
		this->Add(&this->Greeting);
		this->Add(&this->Count);
		this->Add(&this->Second);
		this->Add(&this->Another);
		this->Add(&this->ShowControls);
		this->Add(&this->ShowPictures);
		this->Add(&this->Clock);
		this->Add(&this->Size);
		this->Add(&this->Hint);
		this->Add(&this->Quit);
		this->SetAcceptButton(&this->Greet);
		this->SetCancelButton(&this->Quit);

		this->Blue = this->Menu.Add("Blue background", this, &MainForm::OnBlue);
		this->Menu.Add("Gray background", this, &MainForm::OnGray);
		this->Menu.AddSeparator();
		this->Disable = this->Menu.Add("Disable the buttons", this, &MainForm::OnDisable);
		this->Menu.AddSeparator();
		this->Menu.Add("About " TOS_APP_NAME, this, &MainForm::OnAbout);
		this->Menu.Add("Close", this, &MainForm::OnQuit);
		this->SetContextMenu(&this->Menu);

		this->Resize.Add(this, &MainForm::OnResized);
		this->Activated.Add(this, &MainForm::OnActivated);
		this->Ticker.Tick.Add(this, &MainForm::OnTick);
		this->Ticker.Start();
		this->ShowSize();
	}

protected:
	virtual bool OnClosing(void)
	{
		printf("FormTest %u: closing\n", GetProcessId());
		this->Other.Close();
		this->Controls.Close();
		this->Pictures.Close();
		return true;
	}

private:
	void ShowSize(void)
	{
		char sSize[64];
		snprintf(sSize, sizeof(sSize), "The form is %d x %d pixels.", this->Width(), this->Height());
		this->Size.SetText(sSize);
	}

	void OnGreet(Component *pSender)
	{
		char sGreeting[300];
		snprintf(sGreeting, sizeof(sGreeting), "Hello, %s!", *this->Name.Text() ? this->Name.Text() : "nobody");
		this->Greeting.SetText(sGreeting);
		printf("FormTest %u: %s\n", GetProcessId(), sGreeting);
	}

	void OnCount(Component *pSender)
	{
		char sCount[32];
		this->uClicks++;
		snprintf(sCount, sizeof(sCount), "Clicked %u time%s", this->uClicks, (this->uClicks == 1) ? "" : "s");
		this->Count.SetText(sCount);
		printf("FormTest %u: %s\n", GetProcessId(), sCount);
	}

	void OnSecond(Component *pSender)
	{
		printf("FormTest %u: second form\n", GetProcessId());
		this->Other.Show();
	}

	void OnShowControls(Component *pSender)
	{
		printf("FormTest %u: all controls\n", GetProcessId());
		this->Controls.Show();
	}

	void OnShowPictures(Component *pSender)
	{
		printf("FormTest %u: pictures\n", GetProcessId());
		this->Pictures.Show();
	}

	//The first time: a path after formtest opens the pictures with it.
	void OnActivated(Component *pSender)
	{
		if(this->bStarted)
		{
			return;
		}
		this->bStarted = true;
		const char *sArguments = GetArguments();
		if(sArguments && *sArguments)
		{
			char sPath[APPLICATION_MAX_PATH];
			FullPath(sArguments, sPath);
			this->Pictures.Show();
			this->Pictures.LoadFile(sPath);
		}
	}

	void OnAnother(Component *pSender)
	{
		uint uId = 0;
		const uint uResult = StartApplication(GetApplicationPath(), "", &uId);
		printf("FormTest %u: started another one: %s %u\n", GetProcessId(), (uResult == PROCESS_EXITED) ? "id" : "failed", uId);
	}

	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	void OnQuit(Component *pSender)
	{
		this->Close();
	}

	void OnBlue(Component *pSender)
	{
		this->SetBackColor(RGB(200, 220, 245));
		this->Blue->SetChecked(true);
		printf("FormTest %u: blue\n", GetProcessId());
	}

	void OnGray(Component *pSender)
	{
		this->SetBackColor(COLOR_PARENT);
		this->Blue->SetChecked(false);
		printf("FormTest %u: gray\n", GetProcessId());
	}

	void OnDisable(Component *pSender)
	{
		const bool bEnable = this->Disable->Checked();
		this->Disable->SetChecked(!bEnable);
		this->Count.SetEnabled(bEnable);
		this->Second.SetEnabled(bEnable);
		this->Another.SetEnabled(bEnable);
		printf("FormTest %u: buttons %s\n", GetProcessId(), bEnable ? "enabled" : "disabled");
	}

	void OnResized(Component *pSender)
	{
		this->ShowSize();
	}

	void OnTick(Component *pSender)
	{
		char sClock[48];
		snprintf(sClock, sizeof(sClock), "Running for %u seconds.", ++this->uSeconds);
		this->Clock.SetText(sClock);
	}

	Label NameLabel;
	TextBox Name;
	Button Greet;
	Label Greeting;
	Button Count;
	Button Second;
	Button Another;
	Button ShowControls;
	Button ShowPictures;
	Label Clock;
	Label Size;
	Label Hint;
	Button Quit;
	ContextMenu Menu;
	MenuItem *Blue;
	MenuItem *Disable;
	Timer Ticker;
	SecondForm Other;
	ControlsForm Controls;
	PicturesForm Pictures;
	bool bStarted;
	uint uClicks;
	uint uSeconds;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	MainForm Main;
	const int iResult = Application::Run(&Main);
	printf("FormTest %u: exited\n", GetProcessId());
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
