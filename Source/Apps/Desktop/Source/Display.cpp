////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_DISPLAY_CPP_
#define _DESKTOP_DISPLAY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The page of the preferences with the sizes of the screen, see PreferencesForm.h. A new size is there at once, and the applications
        keep running. It is only written to Settings.yaml when the user says that it is good: after a size that the screen
        can not display, nobody can click on anything, so the old one comes back by itself.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KEEP_SECONDS		15
#define KEEP_INTERVAL		200		//Milliseconds between looks at the time.

//A size in the Tag() of an item of the list.
#define SIZE_TAG(uWidth, uHeight)	((void *)(uintptr_t)(((uWidth) << 16) | (uHeight)))
#define TAG_WIDTH(pTag)				((uint)(uintptr_t)(pTag) >> 16)
#define TAG_HEIGHT(pTag)			((uint)(uintptr_t)(pTag) & 0xFFFF)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

KeepForm::KeepForm(void)
{
	this->uStarted = 0;
	this->SetText("Display");
	this->SetBorderStyle(FORMBORDER_FIXED);
	this->SetCanMinimize(false);
	this->SetCanMaximize(false);
	this->SetShowInTaskbar(false);
	this->SetClientSize(330, 104);

	this->Question.SetText("Keep this size?");
	this->Question.SetLocation(12, 12);
	this->Remaining.SetLocation(12, 36);
	this->GoBack.SetText("Go back");
	this->GoBack.SetLocation(134, 68);
	this->GoBack.SetDialogResult(DIALOG_CANCEL);
	this->Keep.SetText("Keep");
	this->Keep.SetLocation(230, 68);
	this->Keep.SetDialogResult(DIALOG_OK);

	//The first one gets the focus: Enter goes back, for someone who types without seeing anything.
	this->Add(&this->Question);
	this->Add(&this->Remaining);
	this->Add(&this->GoBack);
	this->Add(&this->Keep);
	this->SetCancelButton(&this->GoBack);

	this->Ticker.SetInterval(KEEP_INTERVAL);
	this->Ticker.Tick.Add(this, &KeepForm::OnTick);
}

int KeepForm::Ask(Form *pOwner)
{
	this->uStarted = GetTickCount();
	this->ShowSeconds();
	this->GoBack.Focus();
	this->Ticker.Start();
	const int iResult = this->ShowDialog(pOwner);
	this->Ticker.Stop();
	return iResult;
}

void KeepForm::ShowSeconds(void)
{
	const uint uSeconds = (GetTickCount() - this->uStarted) / 1000;
	const uint uLeft = (uSeconds < KEEP_SECONDS) ? KEEP_SECONDS - uSeconds : 0;
	char sText[64];
	snprintf(sText, sizeof(sText), "The old one comes back in %u second%s.", uLeft, (uLeft == 1) ? "" : "s");
	if(strcmp(sText, this->Remaining.Text()) != 0)
	{
		this->Remaining.SetText(sText);
	}
}

void KeepForm::OnTick(Component *pSender)
{
	this->ShowSeconds();
	if(GetTickCount() - this->uStarted >= KEEP_SECONDS * 1000)
	{
		this->SetDialogResult(DIALOG_CANCEL);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

DisplayPage::DisplayPage(void)
{
	this->AddLabel(&this->Prompt, "The size of the screen, in pixels:", 0, 0);
	this->Sizes.SetBounds(0, 24, 306, 220);
	this->Sizes.ItemActivated.Add(this, &DisplayPage::OnActivated);
	this->Add(&this->Sizes);
}

//Each size once, also when the screen has it with several numbers of colors. The small ones first. Selects the one of the desktop.
void DisplayPage::Load(Preferences *pPrefs)
{
	this->Sizes.Clear();
	GRAPHICSMODE Mode;
	for(uint uIndex = 0; Graphics::GetMode(uIndex, &Mode); uIndex++)
	{
		const uint uPixels = Mode.uWidth * Mode.uHeight;
		int iItem = 0;
		bool bKnown = false;
		for(; iItem < this->Sizes.Count(); iItem++)
		{
			void *pTag = this->Sizes.ItemTag(iItem);
			bKnown = bKnown || pTag == SIZE_TAG(Mode.uWidth, Mode.uHeight);
			if(bKnown || TAG_WIDTH(pTag) * TAG_HEIGHT(pTag) > uPixels)
			{
				break;
			}
		}
		if(!bKnown)
		{
			char sText[32];
			snprintf(sText, sizeof(sText), "%u x %u", Mode.uWidth, Mode.uHeight);
			this->Sizes.Insert(iItem, sText, SIZE_TAG(Mode.uWidth, Mode.uHeight));
		}
	}

	SYSDESKTOPINFO Info;
	if(!Desktop::GetInfo(&Info))
	{
		return;
	}
	for(int iItem = 0; iItem < this->Sizes.Count(); iItem++)
	{
		if(this->Sizes.ItemTag(iItem) == SIZE_TAG(Info.uWidth, Info.uHeight))
		{
			this->Sizes.SetItemDetail(iItem, "now");
			this->Sizes.SetSelectedIndex(iItem);
			this->Sizes.EnsureVisible(iItem);
		}
	}
}

bool DisplayPage::Apply(Form *pOwner, char *sError, uint uErrorSize)
{
	SYSDESKTOPINFO Old;
	const int iItem = this->Sizes.SelectedIndex();
	if(iItem < 0 || !Desktop::GetInfo(&Old))
	{
		return true;
	}
	void *pTag = this->Sizes.ItemTag(iItem);
	const uint uWidth = TAG_WIDTH(pTag);
	const uint uHeight = TAG_HEIGHT(pTag);
	if(uWidth == Old.uWidth && uHeight == Old.uHeight)
	{
		return true;
	}
	if(!Desktop::SetSize(uWidth, uHeight))
	{
		snprintf(sError, uErrorSize, "The screen can not be set to this size.");
		return false;
	}

	if(this->Keep.Ask(pOwner) != DIALOG_OK)
	{
		if(!Desktop::SetSize(Old.uWidth, Old.uHeight))
		{
			snprintf(sError, uErrorSize, "The old size could not be set again.");
		}
		return false;
	}
	if(!DesktopFiles::SaveResolution(uWidth, uHeight))
	{
		snprintf(sError, uErrorSize, "Not saved: %s", FileSystem::LastErrorText());
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
