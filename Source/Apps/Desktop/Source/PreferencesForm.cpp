////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_PREFERENCESFORM_CPP_
#define _DESKTOP_PREFERENCESFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The window of the preferences, and its pages but the one of the display, see PreferencesForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PAGE_TOP			(PREFERENCES_MARGIN + TABSTRIP_HEIGHT + 14)
#define BUTTONS_TOP			(PREFERENCES_HEIGHT - PREFERENCES_MARGIN - 26)
#define PAGE_WIDTH			(PREFERENCES_WIDTH - 2 * PREFERENCES_MARGIN)
#define PAGE_HEIGHT			(BUTTONS_TOP - 28 - PAGE_TOP)
#define ROW_HEIGHT			34
#define CONTROL_X			130		//Of the controls that have their label at the left.
#define DEFAULT_ACCENT		RGB(0, 120, 215)

//For title bars and selections: white text can be read on them.
static const uint gAccents[] = {
	RGB(0, 120, 215), RGB(0, 99, 177), RGB(0, 131, 143), RGB(0, 130, 114), RGB(16, 124, 16), RGB(93, 138, 0), RGB(156, 118, 0), RGB(202, 80, 16),
	RGB(209, 52, 56), RGB(194, 24, 91), RGB(154, 0, 137), RGB(136, 86, 182), RGB(92, 45, 145), RGB(74, 84, 89), RGB(107, 107, 107), RGB(122, 78, 45)
};
static const uint gDesktops[] = {
	RGB(48, 96, 128), RGB(30, 58, 95), RGB(0, 128, 128), RGB(47, 79, 79), RGB(58, 95, 58), RGB(75, 83, 32), RGB(110, 80, 50), RGB(120, 60, 60),
	RGB(92, 53, 102), RGB(0, 0, 128), RGB(58, 110, 165), RGB(0, 0, 0), RGB(32, 32, 32), RGB(64, 64, 64), RGB(128, 128, 128), RGB(200, 205, 210)
};
#define COUNT_OF(Array)		((int)(sizeof(Array) / sizeof((Array)[0])))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ChoiceBox::ChoiceBox(void)
{
	this->sFirst[0] = '\0';
}

const char *ChoiceBox::Value(void)
{
	const int iItem = this->SelectedIndex();
	return (iItem >= 0) ? (const char *)this->ItemTag(iItem) : this->sFirst;
}

void ChoiceBox::Choose(const char *sValue)
{
	snprintf(this->sFirst, sizeof(this->sFirst), "%s", sValue);
	for(int iItem = 0; iItem < this->Count(); iItem++)
	{
		if(strcmpi((const char *)this->ItemTag(iItem), sValue) == 0)
		{
			snprintf(this->sFirst, sizeof(this->sFirst), "%s", (const char *)this->ItemTag(iItem)); //The same with other capitals is no change.
			this->SetSelectedIndex(iItem);
			return;
		}
	}
	this->SetSelectedIndex(this->Add(this->sFirst, this->sFirst));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PreferencesPage::AddLabel(Label *pLabel, const char *sText, int iX, int iY)
{
	pLabel->SetText(sText);
	pLabel->SetLocation(iX, iY);
	this->Add(pLabel);
}

void PreferencesPage::AddRow(Label *pLabel, const char *sText, Control *pControl, int iWidth)
{
	this->AddLabel(pLabel, sText, 0, this->iNextRow + (pControl->Height() - Painter::LineHeight()) / 2);
	pControl->SetBounds(CONTROL_X, this->iNextRow, iWidth, pControl->Height());
	this->Add(pControl);
	this->iNextRow += ROW_HEIGHT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

AppearancePage::AppearancePage(void)
{
	this->uDesktopColor = 0;
	this->AddRow(&this->ThemeLabel, "Theme:", &this->ThemeBox, 200);
	this->OwnAccent.SetText("My own color for title bars and what is selected:");
	this->OwnAccent.SetLocation(0, this->iNextRow + 4);
	this->OwnAccent.CheckedChanged.Add(this, &AppearancePage::OnAccent);
	this->Add(&this->OwnAccent);
	this->Accent.SetColors(gAccents, COUNT_OF(gAccents));
	this->Accent.SetLocation(20, this->iNextRow + 32);
	this->Add(&this->Accent);
	this->AddLabel(&this->DesktopLabel, "The color of the desktop:", 0, this->iNextRow + 100);
	this->Desktop.SetColors(gDesktops, COUNT_OF(gDesktops));
	this->Desktop.SetLocation(20, this->iNextRow + 122);
	this->Add(&this->Desktop);
	this->iNextRow += 190;
	this->AddRow(&this->FontLabel, "Font:", &this->FontBox, 180);
	const int iRow = this->iNextRow - ROW_HEIGHT;
	this->AddLabel(&this->SizeLabel, "Size:", CONTROL_X + 196, iRow + (24 - Painter::LineHeight()) / 2);
	this->SizeBox.SetBounds(CONTROL_X + 232, iRow, 54, 24);
	this->Add(&this->SizeBox);
}

void AppearancePage::OnAccent(Component *pSender)
{
	this->Accent.SetEnabled(this->OwnAccent.Checked());
}

void AppearancePage::Load(Preferences *pPrefs)
{
	this->ThemeBox.Clear();
	const uint uThemes = Theme::List(this->Themes, PREFERENCES_MAX_FILES);
	for(uint uTheme = 0; uTheme < uThemes; uTheme++)
	{
		this->ThemeBox.AddChoice(this->Themes[uTheme].sName, this->Themes[uTheme].sFile);
	}
	this->ThemeBox.Choose(pPrefs->Get("theme", "Light"));

	uint uAccent = DEFAULT_ACCENT;
	this->OwnAccent.SetChecked(SettingsFile::ParseColor(pPrefs->Get("accent", ""), &uAccent));
	this->Accent.SetColor(uAccent);
	this->OnAccent(NULL);
	this->uDesktopColor = DesktopFiles::Color();
	this->Desktop.SetColor(this->uDesktopColor);

	this->FontBox.Clear();
	this->FontBox.AddChoice("System", "System");
	const uint uFonts = Font::List(this->Fonts, PREFERENCES_MAX_FILES);
	for(uint uFont = 0; uFont < uFonts; uFont++)
	{
		this->FontBox.AddChoice(this->Fonts[uFont].sName, this->Fonts[uFont].sName);
	}
	this->FontBox.Choose(pPrefs->FontName());

	static const char * const sSizes[] = { "8", "9", "10", "11", "12" };
	char sSize[12];
	this->SizeBox.Clear();
	for(int iSize = 0; iSize < COUNT_OF(sSizes); iSize++)
	{
		this->SizeBox.AddChoice(sSizes[iSize], sSizes[iSize]);
	}
	snprintf(sSize, sizeof(sSize), "%d", pPrefs->FontSize());
	this->SizeBox.Choose(sSize);
}

const char *AppearancePage::Check(void)
{
	if((this->OwnAccent.Checked() && !this->Accent.IsValid()) || !this->Desktop.IsValid())
	{
		return "Type a color like #306080.";
	}
	return NULL;
}

void AppearancePage::Store(Preferences *pPrefs)
{
	char sAccent[12] = "";
	if(this->OwnAccent.Checked())
	{
		snprintf(sAccent, sizeof(sAccent), "#%06X", this->Accent.Color());
	}
	pPrefs->Set("theme", this->ThemeBox.Value());
	pPrefs->Set("accent", sAccent);
	pPrefs->Set("font", this->FontBox.Value());
	pPrefs->Set("fontSize", this->SizeBox.Value());
}

bool AppearancePage::StoreDesktop(void)
{
	if(this->Desktop.Color() == this->uDesktopColor)
	{
		return true;
	}
	if(!DesktopFiles::SaveColor(this->Desktop.Color()))
	{
		return false;
	}
	this->uDesktopColor = this->Desktop.Color();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ClickTest::ClickTest(ChoiceBox *pTime)
{
	this->pTime = pTime;
	this->uLastClick = 0;
	this->uDoubles = 0;
	this->SetBackColor(COLOR_WINDOW);
}

void ClickTest::OnPaint(Painter *pPainter)
{
	char sText[32] = "Double click here";
	if(this->uDoubles)
	{
		snprintf(sText, sizeof(sText), "%u double click%s", this->uDoubles, (this->uDoubles == 1) ? "" : "s");
	}
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, (this->uDoubles & 1) ? COLOR_SELECT_DIM : COLOR_WINDOW);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
	pPainter->DrawTextAligned(Rect(0, 0, this->iWidth, this->iHeight), sText, COLOR_TEXT, TEXTALIGN_CENTER);
}

void ClickTest::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return;
	}
	const uint uNow = GetTickCount();
	if(this->uLastClick && uNow - this->uLastClick < (uint)atoi(this->pTime->Value()))
	{
		this->uDoubles++;
		this->uLastClick = 0;
		this->Invalidate();
	}
	else{
		this->uLastClick = uNow;
	}
}

MousePage::MousePage(void) : Test(&this->ClickBox)
{
	static const char * const sTimes[][2] = { { "Very fast: 250 ms", "250" }, { "Fast: 375 ms", "375" }, { "Normal: 500 ms", "500" },
		{ "Slow: 700 ms", "700" }, { "Very slow: 900 ms", "900" } };
	static const char * const sLines[][2] = { { "1 line", "1" }, { "2 lines", "2" }, { "3 lines", "3" }, { "4 lines", "4" }, { "5 lines", "5" },
		{ "7 lines", "7" }, { "10 lines", "10" } };
	for(int iTime = 0; iTime < COUNT_OF(sTimes); iTime++)
	{
		this->ClickBox.AddChoice(sTimes[iTime][0], sTimes[iTime][1]);
	}
	for(int iLines = 0; iLines < COUNT_OF(sLines); iLines++)
	{
		this->WheelBox.AddChoice(sLines[iLines][0], sLines[iLines][1]);
	}
	this->AddRow(&this->ClickLabel, "Double click:", &this->ClickBox, 200);
	this->Test.SetSize(200, 60);
	this->AddRow(&this->TestLabel, "Try it:", &this->Test, 200);
	this->iNextRow += 36;
	this->AddRow(&this->WheelLabel, "The wheel scrolls:", &this->WheelBox, 200);
}

void MousePage::Load(Preferences *pPrefs)
{
	char sNumber[12];
	snprintf(sNumber, sizeof(sNumber), "%u", pPrefs->DoubleClickTime());
	this->ClickBox.Choose(sNumber);
	snprintf(sNumber, sizeof(sNumber), "%d", pPrefs->WheelLines());
	this->WheelBox.Choose(sNumber);
}

void MousePage::Store(Preferences *pPrefs)
{
	pPrefs->Set("doubleClickTime", this->ClickBox.Value());
	pPrefs->Set("wheelLines", this->WheelBox.Value());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Without and with the seconds.
static const char * const gTimes[][2] = { { "hh:mm tt", "hh:mm:ss tt" }, { "h:mm tt", "h:mm:ss tt" }, { "HH:mm", "HH:mm:ss" }, { "H:mm", "H:mm:ss" } };
static const char * const gDates[] = { "yyyy-MM-dd", "MM/dd/yyyy", "M/d/yyyy", "dd/MM/yyyy", "dd.MM.yyyy", "d.M.yyyy", "d MMM yyyy", "MMM d, yyyy" };
static const char * const gLongDates[] = { "dddd, MMMM d, yyyy", "dddd, d MMMM yyyy", "MMMM d, yyyy", "d MMMM yyyy", "ddd, MMM d, yyyy", "ddd, d MMM yyyy" };
static const char * const gZones[][2] = {
	{ "-12:00", "" }, { "-11:00", "Pago Pago" }, { "-10:00", "Honolulu" }, { "-09:00", "Anchorage" }, { "-08:00", "Los Angeles" }, { "-07:00", "Denver" },
	{ "-06:00", "Chicago" }, { "-05:00", "New York" }, { "-04:00", "Halifax" }, { "-03:30", "St. John's" }, { "-03:00", "Buenos Aires" },
	{ "-02:00", "" }, { "-01:00", "Azores" }, { "+00:00", "London" }, { "+01:00", "Berlin" }, { "+02:00", "Athens" }, { "+03:00", "Istanbul" },
	{ "+03:30", "Tehran" }, { "+04:00", "Dubai" }, { "+04:30", "Kabul" }, { "+05:00", "Karachi" }, { "+05:30", "Delhi" }, { "+05:45", "Kathmandu" },
	{ "+06:00", "Dhaka" }, { "+06:30", "Yangon" }, { "+07:00", "Bangkok" }, { "+08:00", "Beijing" }, { "+09:00", "Tokyo" }, { "+09:30", "Adelaide" },
	{ "+10:00", "Sydney" }, { "+11:00", "Noumea" }, { "+12:00", "Auckland" }, { "+13:00", "Apia" }, { "+14:00", "Kiritimati" }
};

ClockPage::ClockPage(void)
{
	this->AddRow(&this->TimeLabel, "Time:", &this->TimeBox, 270);
	this->AddRow(&this->DateLabel, "Short date:", &this->DateBox, 270);
	this->AddRow(&this->LongDateLabel, "Long date:", &this->LongDateBox, 270);
	this->iNextRow += 12;
	this->AddRow(&this->ZoneLabel, "Time zone:", &this->ZoneBox, 270);
	this->AddRow(&this->SummerLabel, "Summer time:", &this->SummerBox, 270);
	this->AddLabel(&this->Hint, "The time zone does not change the clock. It is for times that come\nfrom elsewhere, like those of a commit.", 0, this->iNextRow + 6);

	for(int iZone = 0; iZone < COUNT_OF(gZones); iZone++)
	{
		char sText[48];
		snprintf(sText, sizeof(sText), "UTC%s  %s", gZones[iZone][0], gZones[iZone][1]);
		this->ZoneBox.AddChoice(sText, gZones[iZone][0]);
	}
	this->SummerBox.AddChoice("None", "none");
	this->SummerBox.AddChoice("As in the USA and Canada", "us");
	this->SummerBox.AddChoice("As in Europe", "eu");
}

//The items display an example. With the time and the date of now, some of them would look the same: at 11:23, "h:mm" is like "hh:mm".
void ClockPage::Load(Preferences *pPrefs)
{
	char sText[PREFERENCES_TEXT_SIZE];
	SystemTime Morning;
	SystemDate Day;
	Morning.Second = 0;
	Morning.Hour = 9;
	Morning.Minute = 5;
	Day.Year = 2026;
	Day.Month = 3;
	Day.Date = 25;
	Day.Day = 3; //A Wednesday.
	this->TimeBox.Clear();
	for(int iTime = 0; iTime < COUNT_OF(gTimes); iTime++)
	{
		Preferences::Format(gTimes[iTime][0], NULL, &Morning, sText, sizeof(sText));
		this->TimeBox.AddChoice(sText, gTimes[iTime][0]);
	}
	this->DateBox.Clear();
	for(int iDate = 0; iDate < COUNT_OF(gDates); iDate++)
	{
		Preferences::Format(gDates[iDate], &Day, NULL, sText, sizeof(sText));
		this->DateBox.AddChoice(sText, gDates[iDate]);
	}
	this->LongDateBox.Clear();
	for(int iDate = 0; iDate < COUNT_OF(gLongDates); iDate++)
	{
		Preferences::Format(gLongDates[iDate], &Day, NULL, sText, sizeof(sText));
		this->LongDateBox.AddChoice(sText, gLongDates[iDate]);
	}
	this->TimeBox.Choose(pPrefs->Get("shortTime", gTimes[0][0]));
	this->DateBox.Choose(pPrefs->Get("shortDate", gDates[0]));
	this->LongDateBox.Choose(pPrefs->Get("longDate", gLongDates[0]));
	this->ZoneBox.Choose(pPrefs->Get("timeZone", "+00:00"));
	this->SummerBox.Choose(pPrefs->Get("summerTime", "none"));
}

void ClockPage::Store(Preferences *pPrefs)
{
	if(this->TimeBox.IsChanged()) //Otherwise the one with seconds stays, which the user can have changed in the file.
	{
		pPrefs->Set("shortTime", this->TimeBox.Value());
		for(int iTime = 0; iTime < COUNT_OF(gTimes); iTime++)
		{
			if(strcmp(gTimes[iTime][0], this->TimeBox.Value()) == 0)
			{
				pPrefs->Set("longTime", gTimes[iTime][1]);
			}
		}
	}
	pPrefs->Set("shortDate", this->DateBox.Value());
	pPrefs->Set("longDate", this->LongDateBox.Value());
	pPrefs->Set("timeZone", this->ZoneBox.Value());
	pPrefs->Set("summerTime", this->SummerBox.Value());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PreferencesForm::PreferencesForm(void)
{
	static const char * const sNames[PREFERENCES_PAGES] = { "Appearance", "Display", "Mouse", "Clock" };
	this->pPages[0] = &this->Appearance;
	this->pPages[1] = &this->Display;
	this->pPages[2] = &this->Mouse;
	this->pPages[3] = &this->Clock;

	this->SetText("Preferences");
	this->SetBorderStyle(FORMBORDER_FIXED);
	this->SetCanMinimize(false);
	this->SetCanMaximize(false);
	this->SetClientSize(PREFERENCES_WIDTH, PREFERENCES_HEIGHT);

	this->Tabs.SetBounds(PREFERENCES_MARGIN, PREFERENCES_MARGIN, PAGE_WIDTH, TABSTRIP_HEIGHT);
	this->Add(&this->Tabs);
	for(int iPage = 0; iPage < PREFERENCES_PAGES; iPage++)
	{
		this->Tabs.Add(sNames[iPage]);
		this->pPages[iPage]->SetBounds(PREFERENCES_MARGIN, PAGE_TOP, PAGE_WIDTH, PAGE_HEIGHT);
		this->pPages[iPage]->SetVisible(iPage == 0);
		this->Add(this->pPages[iPage]);
	}
	this->Tabs.SelectedIndexChanged.Add(this, &PreferencesForm::OnTab);
	this->Display.Activated.Add(this, &PreferencesForm::OnApply);

	this->Message.SetForeColor(COLOR_ERROR);
	this->Message.SetLocation(PREFERENCES_MARGIN, BUTTONS_TOP - 24);
	this->Ok.SetText("OK");
	this->Ok.SetLocation(PREFERENCES_WIDTH - PREFERENCES_MARGIN - 3 * 88 - 2 * 8, BUTTONS_TOP);
	this->Ok.Click.Add(this, &PreferencesForm::OnOk);
	this->Cancel.SetText("Cancel");
	this->Cancel.SetLocation(PREFERENCES_WIDTH - PREFERENCES_MARGIN - 2 * 88 - 8, BUTTONS_TOP);
	this->Cancel.Click.Add(this, &PreferencesForm::OnCancel);
	this->Apply.SetText("Apply");
	this->Apply.SetLocation(PREFERENCES_WIDTH - PREFERENCES_MARGIN - 88, BUTTONS_TOP);
	this->Apply.Click.Add(this, &PreferencesForm::OnApply);
	this->Add(&this->Message);
	this->Add(&this->Ok);
	this->Add(&this->Cancel);
	this->Add(&this->Apply);
	this->SetAcceptButton(&this->Ok);
	this->SetCancelButton(&this->Cancel);
}

void PreferencesForm::Open(void)
{
	if(!this->IsOpen())
	{
		this->Message.SetText("");
		this->LoadPages();
		this->CenterToScreen();
	}
	this->Show();
	this->Tabs.Focus();
}

void PreferencesForm::LoadPages(void)
{
	Preferences Prefs;
	for(int iPage = 0; iPage < PREFERENCES_PAGES; iPage++)
	{
		this->pPages[iPage]->Load(&Prefs);
	}
}

void PreferencesForm::ShowPage(int iPage)
{
	for(int iOther = 0; iOther < PREFERENCES_PAGES; iOther++)
	{
		this->pPages[iOther]->SetVisible(iOther == iPage);
	}
}

void PreferencesForm::OnTab(Component *pSender)
{
	this->ShowPage(this->Tabs.SelectedIndex());
}

//The size of the screen is last: it asks a question, and the other changes are there already then.
bool PreferencesForm::Save(void)
{
	char sError[160] = "";
	this->Message.SetText("");
	Preferences Prefs;
	for(int iPage = 0; iPage < PREFERENCES_PAGES; iPage++)
	{
		const char *sWrong = this->pPages[iPage]->Check();
		if(sWrong)
		{
			this->Tabs.SetSelectedIndex(iPage);
			this->Message.SetText(sWrong);
			return false;
		}
		this->pPages[iPage]->Store(&Prefs);
	}

	const bool bSaved = Prefs.Save() && this->Appearance.StoreDesktop();
	if(!bSaved)
	{
		snprintf(sError, sizeof(sError), "Not saved: %s", FileSystem::LastErrorText());
	}
	this->Saved.Raise(this);
	Application::RefreshPrefs(true);	//This one first, so that the question below has the new colors.
	Desktop::PreferencesChanged();
	const bool bSize = this->Display.Apply(this, sError, sizeof(sError));
	this->Message.SetText(sError);
	this->LoadPages();
	return bSaved && bSize;
}

void PreferencesForm::OnOk(Component *pSender)
{
	if(this->Save())
	{
		this->Close();
	}
}

void PreferencesForm::OnApply(Component *pSender)
{
	this->Save();
}

void PreferencesForm::OnCancel(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
