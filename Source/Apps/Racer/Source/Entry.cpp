////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_ENTRY_CPP_
#define _RACER_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Racer: a race with cars against the computer, on three tracks. Everything in the picture is three-dimensional and drawn by the CPUs, all of
        them at once.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "RacerView.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RacerForm : public Form {
public:
	RacerForm(void)
	{
		this->SetText("TediOS Grand Prix");
		this->SetMinimumSize(340, 260);

		ContextMenu *pGame = this->Bar.Add("&Game");
		pGame->Add("&New race", this, &RacerForm::OnNew)->SetShortcut(KEY_F2, 0);
		this->pPause = pGame->Add("&Pause", this, &RacerForm::OnPause);
		pGame->Add("Back to the &title", this, &RacerForm::OnTitle);
		pGame->AddSeparator();
		pGame->Add("E&xit", this, &RacerForm::OnExit);
		ContextMenu *pView = this->Bar.Add("&View");
		pView->Add("Next &camera\tC", this, &RacerForm::OnCamera);
		this->pMirror = pView->Add("&Mirror\tM", this, &RacerForm::OnMirror);
		this->pDetails = pView->Add("&Frames per second\tF", this, &RacerForm::OnDetails);
		pView->AddSeparator();
		for(int iSize = 0; iSize < VIEW_SIZES; iSize++)
		{
			this->pSizes[iSize] = pView->Add(RacerView::SizeText(iSize), this, &RacerForm::OnSize);
		}
		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&Keys", this, &RacerForm::OnHelp)->SetShortcut(KEY_F1, 0);
		pHelp->AddSeparator();
		pHelp->Add("&About " TOS_APP_NAME, this, &RacerForm::OnAbout);
		pGame->Opening.Add(this, &RacerForm::OnMenu);
		pView->Opening.Add(this, &RacerForm::OnMenu);
		this->SetMainMenu(&this->Bar);

		this->Add(&this->View);
		this->Resize.Add(this, &RacerForm::OnResized);
		this->SetClientSize(960, 600 + this->ContentRect().iY);
		this->View.Start();
		this->View.Focus();
	}

private:
	void OnResized(Component *pSender) { this->View.SetBounds(this->ContentRect().iX, this->ContentRect().iY, this->ContentRect().iWidth, this->ContentRect().iHeight); }
	void OnNew(Component *pSender) { this->View.StartRace(); }
	void OnPause(Component *pSender) { this->View.TogglePause(); }
	void OnTitle(Component *pSender) { this->View.ShowTitle(); }
	void OnExit(Component *pSender) { this->Close(); }
	void OnCamera(Component *pSender) { this->View.NextCamera(); }
	void OnMirror(Component *pSender) { this->View.ToggleMirror(); }
	void OnDetails(Component *pSender) { this->View.ToggleDetails(); }

	void OnSize(Component *pSender)
	{
		for(int iSize = 0; iSize < VIEW_SIZES; iSize++)
		{
			if(pSender == this->pSizes[iSize])
			{
				this->View.SetSize(iSize);
			}
		}
	}

	void OnMenu(Component *pSender)
	{
		this->pPause->SetEnabled(this->View.IsPlaying());
		this->pPause->SetChecked(this->View.IsPaused());
		this->pMirror->SetChecked(this->View.HasMirror());
		this->pDetails->SetChecked(this->View.HasDetails());
		for(int iSize = 0; iSize < VIEW_SIZES; iSize++)
		{
			this->pSizes[iSize]->SetChecked(iSize == this->View.Size());
		}
	}

	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	void OnHelp(Component *pSender)
	{
		MessageBox::Show(this, "Up or W: faster\nDown or S: brake, and back when the car stands\nLeft and Right, or A and D: steer\nSpace: hand brake, to slide around a curve\n"
			"R: back on the road\nC: another camera\nM: the mirror\nF: frames per second\nP or Esc: pause\n\nClose behind another car there is less wind: use that to pass it.",
			"Keys", MB_OK, ICON_INFORMATION);
	}

	RacerView View;
	MainMenu Bar;
	MenuItem *pPause;
	MenuItem *pMirror;
	MenuItem *pDetails;
	MenuItem *pSizes[VIEW_SIZES];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	RacerForm *pMain = new RacerForm(); //Too large for the stack.
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
