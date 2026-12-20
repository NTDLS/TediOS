////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_BROWSERFORM_CPP_
#define _BROWSER_BROWSERFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of BrowserForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "BrowserForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BAR_HEIGHT		32
#define BUTTON_SIZE		26
#define TICK_TIME		50
#define MIN_REFRESH		1000	//A page can not make the browser go round faster than this.

static const char gPageStyle[] = "<style>body{color:#222;margin:16px 24px}h1{color:#005499}td{padding:2px 16px 2px 0}.g{color:#808080}</style>";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IconButton::SetIcon(const char *sName, const char *sInstead)
{
	this->pIcon = Icons::Get(sName, ICONS_SMALL);
	this->SetText(this->pIcon ? "" : sInstead);
	this->Invalidate();
}

void IconButton::OnPaint(Painter *pPainter)
{
	Button::OnPaint(pPainter);
	if(this->pIcon)
	{
		pPainter->DrawImage((this->iWidth - ICONS_SMALL) / 2, (this->iHeight - ICONS_SMALL) / 2, this->pIcon, this->Enabled() ? 255 : 80);
	}
}

bool AddressBox::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_RETURN || pKey->uKey == KEY_ESCAPE)
	{
		(pKey->uKey == KEY_RETURN ? this->Enter : this->Leave).Raise(this);
		return true;
	}
	return TextBox::OnKeyDown(pKey);
}

void AddressBox::OnGotFocus(void)
{
	this->SelectAll();
	TextBox::OnGotFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BrowserForm::BrowserForm(void) : Marks("Bookmarks.yaml", 1000), History("History.yaml", 0)
{
	this->sWanted[0] = '\0';
	this->bMakeNext = false;
	this->HowWanted = OPEN_NEW;
	this->iVisitWanted = 0;
	this->iScrollWanted = 0;
	this->bPageLoading = false;
	this->bFailed = false;
	this->uStarted = 0;
	this->iVisits = 0;
	this->iVisit = -1;
	this->sRefresh[0] = '\0';
	this->uRefreshAt = 0;

	this->SetText("Browser");
	this->SetSize(860, 620);
	this->SetMinimumSize(360, 240);

	ContextMenu *pFile = this->Menu.Add("&File");
	pFile->Add("Open &address", this, &BrowserForm::OnOpenAddress)->SetShortcut(KEY_L, KEYMOD_CTRL);
	pFile->Add("&Open file...", this, &BrowserForm::OnOpenFile)->SetShortcut(KEY_O, KEYMOD_CTRL);
	pFile->Add("&Save page as...", this, &BrowserForm::OnSave)->SetShortcut(KEY_S, KEYMOD_CTRL);
	pFile->AddSeparator();
	pFile->Add("E&xit", this, &BrowserForm::OnExit);

	ContextMenu *pGo = this->Menu.Add("&Go");
	pGo->Add("&Back", this, &BrowserForm::OnBack)->SetShortcut(KEY_ARROWLEFT, KEYMOD_ALT);
	pGo->Add("&Forward", this, &BrowserForm::OnForward)->SetShortcut(KEY_ARROWRIGHT, KEYMOD_ALT);
	pGo->Add("&Reload", this, &BrowserForm::OnReload)->SetShortcut(KEY_F5, 0);
	pGo->Add("&Home", this, &BrowserForm::OnHome)->SetShortcut(KEY_HOME, KEYMOD_ALT);
	pGo->AddSeparator();
	pGo->Add("H&istory", this, &BrowserForm::OnHistory)->SetShortcut(KEY_H, KEYMOD_CTRL);

	this->pMarksMenu = this->Menu.Add("&Bookmarks");
	this->pMarksMenu->Opening.Add(this, &BrowserForm::OnMarksOpening);
	this->OnMarksOpening(NULL); //The shortcuts have to work before it is opened.

	ContextMenu *pView = this->Menu.Add("&View");
	pView->Opening.Add(this, &BrowserForm::OnViewOpening);
	this->pPicturesItem = pView->Add("&Pictures", this, &BrowserForm::OnPictures);
	this->pStylesItem = pView->Add("&Styles of the page", this, &BrowserForm::OnStyles);
	pView->AddSeparator();
	pView->Add("Page s&ource", this, &BrowserForm::OnSource)->SetShortcut(KEY_U, KEYMOD_CTRL);

	ContextMenu *pHelp = this->Menu.Add("&Help");
	pHelp->Add("&About " TOS_APP_NAME, this, &BrowserForm::OnAbout);
	this->SetMainMenu(&this->Menu);
	this->SetStatusBar(&this->Status);

	const Rect rContent = this->ContentRect();
	const int iTop = rContent.iY + (BAR_HEIGHT - BUTTON_SIZE) / 2;
	IconButton *pButtons[] = { &this->Back, &this->Forward, &this->Reload, &this->Home };
	for(int iButton = 0; iButton < 4; iButton++)
	{
		pButtons[iButton]->SetBounds(rContent.iX + 4 + iButton * (BUTTON_SIZE + 4), iTop, BUTTON_SIZE, BUTTON_SIZE);
		pButtons[iButton]->SetTabStop(false);
		this->Add(pButtons[iButton]);
	}
	this->Back.SetIcon("ButtonBack", "<");
	this->Back.Click.Add(this, &BrowserForm::OnBack);
	this->Forward.SetIcon("ButtonNext", ">");
	this->Forward.Click.Add(this, &BrowserForm::OnForward);
	this->Reload.Click.Add(this, &BrowserForm::OnReload);
	this->Home.SetIcon("Home", "H");
	this->Home.Click.Add(this, &BrowserForm::OnHome);

	this->Mark.SetIcon("Star", "*");
	this->Mark.SetBounds(rContent.Right() - BUTTON_SIZE - 4, iTop, BUTTON_SIZE, BUTTON_SIZE);
	this->Mark.SetAnchor(ANCHOR_RIGHT | ANCHOR_TOP);
	this->Mark.SetTabStop(false);
	this->Mark.Click.Add(this, &BrowserForm::OnMark);
	this->Add(&this->Mark);

	const int iAddress = this->Home.Bounds().Right() + 6;
	this->Address.SetMaxLength(URL_MAX - 1);
	this->Address.SetBounds(iAddress, iTop + 1, this->Mark.Left() - iAddress - 6, BUTTON_SIZE - 2);
	this->Address.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);
	this->Address.Enter.Add(this, &BrowserForm::OnAddress);
	this->Address.Leave.Add(this, &BrowserForm::OnAddressLeave);
	this->Add(&this->Address);

	this->View.SetLoader(&this->Loading);
	this->View.SetBounds(rContent.iX, rContent.iY + BAR_HEIGHT, rContent.iWidth, rContent.iHeight - BAR_HEIGHT);
	this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->View.LinkClicked.Add(this, &BrowserForm::OnLink);
	this->View.HoverChanged.Add(this, &BrowserForm::OnHover);
	this->Add(&this->View);
	this->View.FocusPage();

	this->Tick.SetInterval(TICK_TIME);
	this->Tick.Tick.Add(this, &BrowserForm::OnTick);
}

BrowserForm::~BrowserForm(void)
{
	for(int iVisit = 0; iVisit < this->iVisits; iVisit++)
	{
		free(this->Visits[iVisit].sUrl);
	}
}

void BrowserForm::Start(const char *sAddress)
{
	char sError[256];
	char sUrl[URL_MAX];
	char sFull[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	if(!this->Settings.Load(sError, sizeof(sError)))
	{
		this->Status.SetText(sError);
	}
	this->Marks.Load();
	this->History.SetMaximum(this->Settings.uHistory);
	this->History.Load();
	this->View.SetOptions(this->Settings.bPictures, this->Settings.bStyles);
	this->Loading.Start();
	this->Tick.Start();
	if(*sAddress && FullPath(sAddress, sFull) && FileSystem::GetFileInfo(sFull, &Info) && Url::FromPath(sFull, sUrl))
	{
		this->Open(sUrl, NULL, OPEN_NEW);
	}
	else{
		this->Open((*sAddress && Url::FromTyped(sAddress, "", sUrl)) ? sUrl : this->Settings.sHome, NULL, OPEN_NEW);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Asks for a page. The one before stays until it comes.
void BrowserForm::Open(const char *sUrl, const char *sPost, OPEN How, int iVisit)
{
	//A part of this page: nothing to load.
	const char *sPart = Url::Fragment(sUrl);
	if(How == OPEN_NEW && sPart && !sPost && this->iVisit >= 0 && Url::SamePage(sUrl, this->View.PageUrl()))
	{
		this->AddVisit(sUrl);
		this->View.ScrollToAnchor(sPart);
		this->Address.SetText(sUrl);
		this->UpdateButtons();
		return;
	}

	this->StopLoading();
	CopyText(this->sWanted, sizeof(this->sWanted), sUrl);
	this->HowWanted = How;
	this->iVisitWanted = iVisit;
	this->iScrollWanted = (How == OPEN_VISIT) ? this->Visits[iVisit].iScroll : (How == OPEN_AGAIN) ? this->View.ScrollY() : 0;
	this->sRefresh[0] = '\0';
	this->uStarted = GetTickCount();
	this->bPageLoading = true;
	this->bMakeNext = Url::Is(sUrl, "about");
	if(!this->bMakeNext && !this->Loading.Add(LOAD_PAGE, sUrl, sPost, true, 0))
	{
		this->bPageLoading = false;
	}
	this->Address.SetText(sUrl);
	this->UpdateButtons();
	this->UpdateStatus();
}

void BrowserForm::StopLoading(void)
{
	this->Loading.CancelAll();
	this->bPageLoading = false;
	this->bMakeNext = false;
	this->sWanted[0] = '\0';
}

void BrowserForm::OnTick(Component *pSender)
{
	if(this->bMakeNext)
	{
		char sUrl[URL_MAX];
		strcpy(sUrl, this->sWanted);
		this->bMakeNext = false;
		this->ShowAbout(sUrl);
	}
	bool bAny = false;
	while(LOADJOB *pJob = this->Loading.TakeDone())
	{
		bAny = true;
		if(pJob->uKind == LOAD_PAGE)
		{
			this->PageDone(pJob);
		}
		else{
			this->View.ResourceDone(pJob);
		}
		Loader::Free(pJob);
	}
	if(bAny)
	{
		this->View.UpdateLayout();
		if(this->iScrollWanted && !this->bPageLoading)
		{
			this->View.ScrollTo(0, this->iScrollWanted); //The pictures made it longer.
			this->iScrollWanted = this->Loading.Pending() ? this->iScrollWanted : 0;
		}
		this->UpdateButtons();
	}
	if(this->sRefresh[0] && !this->bPageLoading && (int)(GetTickCount() - this->uRefreshAt) >= 0)
	{
		char sUrl[URL_MAX];
		strcpy(sUrl, this->sRefresh);
		this->Open(sUrl, NULL, OPEN_AGAIN);
	}
	this->UpdateStatus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool StartsWith(const char *sText, const char *sStart)
{
	return strncmp(sText, sStart, strlen(sStart)) == 0;
}

void BrowserForm::PageDone(LOADJOB *pJob)
{
	const HttpResponse *pResponse = &pJob->Response;
	this->bPageLoading = false;
	if(pResponse->Failed())
	{
		this->ShowError(pResponse->sUrl, pResponse);
		return;
	}

	//Where it was sent on to, with the part of the page that was asked.
	char sUrl[URL_MAX];
	strcpy(sUrl, pResponse->sUrl);
	const char *sPart = Url::Fragment(pJob->sUrl);
	if(sPart && !Url::Fragment(sUrl) && strlen(sUrl) + strlen(sPart) + 2 < URL_MAX)
	{
		strcat(sUrl, "#");
		strcat(sUrl, sPart);
	}

	const char *sType = pResponse->sType;
	const char *pBody = pResponse->Body.Text();
	const uint uLength = pResponse->Body.Length();
	const bool bLocal = Url::Is(sUrl, "file");
	bool bBinary = false;
	bool bTags = false;
	for(uint uChar = 0; uChar < uLength && uChar < 512; uChar++)
	{
		bBinary = bBinary || pBody[uChar] == '\0';
		bTags = bTags || pBody[uChar] == '<';
	}
	if(!*sType)
	{
		sType = bBinary ? "application/octet-stream" : bTags ? "text/html" : "text/plain"; //The server did not say.
	}
	if(StartsWith(sType, "text/html") || StartsWith(sType, "application/xhtml"))
	{
		this->Source.Clear();
		this->Source.Add(pBody, uLength);
		this->Show(sUrl, pBody, uLength, pResponse->sCharset, bLocal);
		char sNext[URL_MAX];
		uint uSeconds;
		if(this->View.Refresh(&uSeconds, sNext) && uSeconds < 3600 && (!Url::Is(sNext, "file") || bLocal) && !Url::Is(sNext, "about"))
		{
			strcpy(this->sRefresh, sNext);
			this->uRefreshAt = GetTickCount() + uSeconds * 1000 + MIN_REFRESH;
		}
	}
	else if(StartsWith(sType, "image/png") || StartsWith(sType, "image/bmp") || StartsWith(sType, "image/x-ms-bmp"))
	{
		this->Source.Clear();
		this->Source.Add(pBody, uLength);
		this->ShowPicture(sUrl, bLocal);
	}
	else if(!bBinary && (StartsWith(sType, "text/") || InStr("json", sType) >= 0 || InStr("xml", sType) >= 0 || InStr("javascript", sType) >= 0 || InStr("yaml", sType) >= 0))
	{
		this->Source.Clear();
		this->Source.Add(pBody, uLength);
		this->ShowText(sUrl, &this->Source);
	}
	else{
		//Not a page: the one before stays.
		this->Address.SetText(this->View.PageUrl());
		this->UpdateButtons();
		this->SaveAs(sUrl, pBody, uLength);
	}
}

//Displays a page, and remembers it.
void BrowserForm::Show(const char *sUrl, const char *pHtml, uint uLength, const char *sCharset, bool bLocal)
{
	const char *sPart = Url::Fragment(sUrl);
	if(this->HowWanted == OPEN_NEW)
	{
		this->AddVisit(sUrl);
	}
	else if(this->HowWanted == OPEN_VISIT)
	{
		if(this->iVisit >= 0)
		{
			this->Visits[this->iVisit].iScroll = this->View.ScrollY();
		}
		this->iVisit = this->iVisitWanted;
	}
	this->bPageLoading = false;
	this->sWanted[0] = '\0';
	this->View.ShowHtml(sUrl, pHtml, uLength, sCharset, bLocal);
	if(sPart && this->HowWanted != OPEN_VISIT)
	{
		this->View.ScrollToAnchor(sPart);
	}
	else if(this->iScrollWanted)
	{
		this->View.ScrollTo(0, this->iScrollWanted);
	}
	this->Address.SetText(sUrl);
	this->SetTitle();
	if(this->HowWanted == OPEN_NEW && !this->bFailed && Url::Is(sUrl, "http") && this->Settings.uHistory)
	{
		const int iBefore = this->History.Find(sUrl);
		if(iBefore >= 0)
		{
			this->History.Remove(iBefore);
		}
		this->History.Add(this->View.Title(), sUrl);
		this->History.Save();
	}
	this->UpdateButtons();
}

void BrowserForm::AddVisit(const char *sUrl)
{
	if(this->iVisit >= 0)
	{
		this->Visits[this->iVisit].iScroll = this->View.ScrollY();
	}
	while(this->iVisits > this->iVisit + 1)
	{
		free(this->Visits[--this->iVisits].sUrl); //"Forward" ends here.
	}
	if(this->iVisits == MAX_VISITS)
	{
		free(this->Visits[0].sUrl);
		this->iVisits--;
		memmove(&this->Visits[0], &this->Visits[1], this->iVisits * sizeof(VISIT));
	}
	char *sCopy = CopyString(sUrl);
	if(sCopy)
	{
		this->Visits[this->iVisits].sUrl = sCopy;
		this->Visits[this->iVisits].iScroll = 0;
		this->iVisits++;
	}
	this->iVisit = this->iVisits - 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BrowserForm::ShowError(const char *sUrl, const HttpResponse *pResponse)
{
	TextBuffer Html;
	TextBuffer Address;
	Charset::UTF8ToFont(&Address, sUrl);
	Html.Add("<title>No page</title>");
	Html.Add(gPageStyle);
	Html.Add(pResponse->bNeedsHttps ? "<h1>This page needs HTTPS</h1><p>" : "<h1>The page can not be displayed</h1><p>");
	Html.AddHtml(pResponse->sError);
	Html.Add("<p class=g>");
	Html.AddHtml(Address.Text());
	this->Source.Clear();
	this->bFailed = true;
	this->Show(sUrl, Html.Text(), Html.Length(), "utf-8", false);
	this->bFailed = false;
}

void BrowserForm::ShowText(const char *sUrl, const TextBuffer *pText)
{
	TextBuffer Html;
	Html.Reserve(pText->Length() + pText->Length() / 8 + 64);
	char sName[FILE_MAX_NAME];
	Url::FileName(sUrl, sName, sizeof(sName));
	Html.Add("<title>");
	Html.AddHtml(sName);
	Html.Add("</title><pre>\n");
	for(uint uChar = 0; uChar < pText->Length(); uChar++)
	{
		const char cChar = pText->Text()[uChar];
		if(cChar == '<' || cChar == '&')
		{
			Html.Add(cChar == '<' ? "&lt;" : "&amp;");
		}
		else{
			Html.Add(cChar);
		}
	}
	this->Show(sUrl, Html.Text(), Html.Length(), "", false);
}

void BrowserForm::ShowPicture(const char *sUrl, bool bLocal)
{
	TextBuffer Html;
	char sName[FILE_MAX_NAME];
	Url::FileName(sUrl, sName, sizeof(sName));
	Html.Add("<title>");
	Html.AddHtml(sName);
	Html.Add("</title><img alt=\"\" src=\"");
	Html.AddHtml(sUrl);
	Html.Add("\">");
	this->Show(sUrl, Html.Text(), Html.Length(), "utf-8", bLocal);
}

void BrowserForm::ListPage(const PageList *pList, bool bHistory, TextBuffer *pOut)
{
	if(!pList->Count())
	{
		pOut->Add(bHistory ? "<p>No pages were visited." : "<p>There are no bookmarks. The star next to the address adds one.");
		return;
	}
	pOut->Add("<table cellspacing=0>");
	for(uint uPage = 0; uPage < pList->Count(); uPage++)
	{
		const uint uIndex = bHistory ? pList->Count() - 1 - uPage : uPage;
		const PageList::PAGE *pPage = pList->Page(uIndex);
		pOut->Add("<tr>");
		if(bHistory)
		{
			pOut->Add("<td class=g nowrap>");
			pOut->AddHtml(pPage->sTime);
		}
		pOut->Add("<td><a href=\"");
		pOut->AddHtml(pPage->sUrl);
		pOut->Add("\">");
		pOut->AddHtml(pPage->sTitle);
		pOut->Add("</a>");
		if(!bHistory)
		{
			pOut->Add("<td><a href=\"about:remove?");
			pOut->AddNumber(uIndex);
			pOut->Add("\">Remove</a>");
		}
	}
	pOut->Add("</table>");
}

void BrowserForm::ShowAbout(const char *sUrl)
{
	const char *sPage = sUrl + 6;
	TextBuffer Html;
	if(StartsWith(sPage, "remove?"))
	{
		this->Marks.Remove(atoi(sPage + 7));
		this->Marks.Save();
		this->HowWanted = OPEN_AGAIN;
		sPage = "bookmarks";
	}
	else if(strcmp(sPage, "clear-history") == 0)
	{
		this->History.Clear();
		this->History.Save();
		this->HowWanted = OPEN_AGAIN;
		sPage = "history";
	}
	char sAddress[32];
	if(strcmp(sPage, "bookmarks") == 0)
	{
		Html.Add("<title>Bookmarks</title>");
		Html.Add(gPageStyle);
		Html.Add("<h1>Bookmarks</h1>");
		this->ListPage(&this->Marks, false, &Html);
	}
	else if(strcmp(sPage, "history") == 0)
	{
		Html.Add("<title>History</title>");
		Html.Add(gPageStyle);
		Html.Add("<h1>History</h1>");
		this->ListPage(&this->History, true, &Html);
		Html.Add(this->History.Count() ? "<p><a href=\"about:clear-history\">Clear the history</a>" : "");
	}
	else{
		sPage = "blank";
	}
	snprintf(sAddress, sizeof(sAddress), "about:%s", sPage);
	this->Source.Clear();
	this->Show(sAddress, Html.Text(), Html.Length(), "utf-8", false);
}

//Asks where to put a file that is no page, or a page with "Save page as".
void BrowserForm::SaveAs(const char *sUrl, const char *pData, uint uLength)
{
	char sName[FILE_MAX_NAME];
	Url::FileName(sUrl, sName, sizeof(sName));
	FileSystem::CreateDirectory(this->Settings.sDownloads); //The first time.
	SaveFileDialog Dialog;
	Dialog.SetDirectory(this->Settings.sDownloads);
	Dialog.SetFileName(sName);
	if(Dialog.ShowDialog(this) != DIALOG_OK)
	{
		return;
	}
	File Output;
	if(!Output.Open(Dialog.FileName(), FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) || Output.Write(pData, uLength) != uLength)
	{
		char sError[200];
		snprintf(sError, sizeof(sError), "The file could not be saved: %s", FileSystem::LastErrorText());
		Output.Close();
		MessageBox::Show(this, sError, "Browser", MB_OK, ICON_ERROR);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BrowserForm::SetTitle(void)
{
	char sTitle[200];
	const char *sPage = this->View.Title();
	snprintf(sTitle, sizeof(sTitle), "%s - Browser", *sPage ? sPage : this->View.PageUrl());
	this->SetText(sTitle);
}

void BrowserForm::UpdateButtons(void)
{
	this->Back.SetEnabled(this->iVisit > 0);
	this->Forward.SetEnabled(this->iVisit >= 0 && this->iVisit + 1 < this->iVisits);
	this->Reload.SetIcon(this->bPageLoading ? "Stop" : "Refresh", this->bPageLoading ? "x" : "R");
	this->Reload.SetEnabled(this->bPageLoading || this->iVisit >= 0);
}

void BrowserForm::UpdateStatus(void)
{
	char sText[URL_MAX + 64];
	const uint uPending = this->Loading.Pending();
	sText[0] = '\0';
	if(*this->View.HoverUrl())
	{
		strcpy(sText, this->View.HoverUrl());
	}
	else if(this->bPageLoading || uPending)
	{
		const uint uBytes = this->Loading.Received();
		const uint uSeconds = (GetTickCount() - this->uStarted) / 1000;
		char sSize[32] = "";
		if(uBytes)
		{
			snprintf(sSize, sizeof(sSize), " %u KB", (uBytes + 1023) / 1024);
		}
		if(this->bPageLoading)
		{
			snprintf(sText, sizeof(sText), "Opening %s%s", this->sWanted, sSize);
			if(uSeconds >= 2)
			{
				snprintf(sText + strlen(sText), 32, ", %u s", uSeconds);
			}
		}
		else{
			snprintf(sText, sizeof(sText), "Loading %u more%s", uPending, sSize);
		}
	}
	else if(this->sRefresh[0])
	{
		snprintf(sText, sizeof(sText), "Goes on to %s", this->sRefresh);
	}
	if(strcmp(sText, this->Status.Text()) != 0)
	{
		this->Status.SetText(sText);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BrowserForm::OnLink(Component *pSender)
{
	const char *sUrl = this->View.TargetUrl();
	const char *sPage = this->View.PageUrl();
	const bool bWeb = Url::Is(sUrl, "http") || Url::Is(sUrl, "https");
	//Only its own pages can change the bookmarks, and only those of the disk can open files.
	const bool bAllowed = bWeb || (Url::Is(sUrl, "about") && (Url::Is(sPage, "about") || Url::Is(sPage, "file")))
		|| (Url::Is(sUrl, "file") && (Url::Is(sPage, "file") || Url::Is(sPage, "about")));
	if(bAllowed)
	{
		this->Open(sUrl, this->View.TargetPost(), OPEN_NEW);
		return;
	}
	MessageBox::Show(this, Url::Is(sUrl, "file") ? "A page of the web can not open files of this system."
		: "This link is not for a web browser, or needs a script.", "Browser", MB_OK, ICON_INFORMATION);
}

void BrowserForm::OnHover(Component *pSender)
{
	this->UpdateStatus();
}

void BrowserForm::OnAddress(Component *pSender)
{
	TextBuffer Typed;
	char sUrl[URL_MAX];
	Typed.Add(this->Address.Text());
	if(Url::FromTyped(Typed.Text(), this->Settings.sSearch, sUrl))
	{
		this->View.FocusPage();
		this->Open(sUrl, NULL, OPEN_NEW);
	}
}

void BrowserForm::OnAddressLeave(Component *pSender)
{
	this->Address.SetText(this->View.PageUrl());
	this->View.FocusPage();
}

void BrowserForm::OnBack(Component *pSender)
{
	if(this->iVisit > 0)
	{
		char sUrl[URL_MAX];
		CopyText(sUrl, sizeof(sUrl), this->Visits[this->iVisit - 1].sUrl);
		this->Open(sUrl, NULL, OPEN_VISIT, this->iVisit - 1);
	}
}

void BrowserForm::OnForward(Component *pSender)
{
	if(this->iVisit >= 0 && this->iVisit + 1 < this->iVisits)
	{
		char sUrl[URL_MAX];
		CopyText(sUrl, sizeof(sUrl), this->Visits[this->iVisit + 1].sUrl);
		this->Open(sUrl, NULL, OPEN_VISIT, this->iVisit + 1);
	}
}

void BrowserForm::OnReload(Component *pSender)
{
	if(this->bPageLoading)
	{
		this->StopLoading();
		this->Address.SetText(this->View.PageUrl());
		this->UpdateButtons();
		this->UpdateStatus();
	}
	else if(this->iVisit >= 0)
	{
		char sUrl[URL_MAX];
		CopyText(sUrl, sizeof(sUrl), this->Visits[this->iVisit].sUrl);
		this->Open(sUrl, NULL, OPEN_AGAIN);
	}
}

void BrowserForm::OnHome(Component *pSender)
{
	this->Open(this->Settings.sHome, NULL, OPEN_NEW);
}

bool BrowserForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_ESCAPE && this->bPageLoading)
	{
		this->OnReload(NULL);
		return true;
	}
	if(pKey->uKey == KEY_BACKSPACE && !pKey->uModifiers)
	{
		this->OnBack(NULL);
		return true;
	}
	return Form::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BrowserForm::OnOpenAddress(Component *pSender)
{
	this->Address.Focus();
	this->Address.SelectAll();
}

void BrowserForm::OnOpenFile(Component *pSender)
{
	OpenFileDialog Dialog;
	char sUrl[URL_MAX];
	if(Dialog.ShowDialog(this) == DIALOG_OK && Url::FromPath(Dialog.FileName(), sUrl))
	{
		this->Open(sUrl, NULL, OPEN_NEW);
	}
}

void BrowserForm::OnSave(Component *pSender)
{
	if(this->Source.Length())
	{
		this->SaveAs(this->View.PageUrl(), this->Source.Text(), this->Source.Length());
	}
}

//The text of the page, as a page of its own.
void BrowserForm::OnSource(Component *pSender)
{
	if(this->Source.Length())
	{
		char sUrl[URL_MAX];
		CopyText(sUrl, sizeof(sUrl), this->View.PageUrl());
		this->HowWanted = OPEN_AGAIN; //"Reload" displays the page again.
		this->iScrollWanted = 0;
		this->StopLoading();
		this->ShowText(sUrl, &this->Source);
	}
}

void BrowserForm::OnExit(Component *pSender)
{
	this->Close();
}

void BrowserForm::OnMark(Component *pSender)
{
	const char *sUrl = this->View.PageUrl();
	if(!*sUrl || Url::Is(sUrl, "about"))
	{
		return;
	}
	if(this->Marks.Find(sUrl) >= 0)
	{
		MessageBox::Show(this, "This page is already one of the bookmarks.", "Bookmarks", MB_OK, ICON_INFORMATION);
		return;
	}
	char sTitle[MAX_TITLE];
	CopyText(sTitle, sizeof(sTitle), *this->View.Title() ? this->View.Title() : sUrl);
	if(InputBox::Show(this, "Add a bookmark", "The name of the bookmark:", sTitle, sizeof(sTitle)))
	{
		this->Marks.Add(sTitle, sUrl);
		if(!this->Marks.Save())
		{
			MessageBox::Show(this, "The bookmarks could not be saved.", "Bookmarks", MB_OK, ICON_ERROR);
		}
	}
}

void BrowserForm::OnMarks(Component *pSender)
{
	this->Open("about:bookmarks", NULL, OPEN_NEW);
}

void BrowserForm::OnHistory(Component *pSender)
{
	this->Open("about:history", NULL, OPEN_NEW);
}

void BrowserForm::OnMarksOpening(Component *pSender)
{
	this->pMarksMenu->Clear();
	this->pMarksMenu->Add("&Add this page...", this, &BrowserForm::OnMark)->SetShortcut(KEY_D, KEYMOD_CTRL);
	this->pMarksMenu->Add("&Display all", this, &BrowserForm::OnMarks)->SetShortcut(KEY_B, KEYMOD_CTRL);
	if(this->Marks.Count())
	{
		this->pMarksMenu->AddSeparator();
	}
	for(uint uMark = 0; uMark < this->Marks.Count() && uMark < MAX_MENU_MARKS; uMark++)
	{
		//A "&" in a title is not a letter to choose it with.
		TextBuffer Title;
		for(const char *pChar = this->Marks.Page(uMark)->sTitle; *pChar && Title.Length() < 50; pChar++)
		{
			Title.Add(*pChar == '&' ? "&" : "");
			Title.Add(*pChar);
		}
		this->pMarksMenu->Add(Title.Text(), this, &BrowserForm::OnMarkItem)->SetTag((void *)(uintptr_t)uMark);
	}
}

void BrowserForm::OnMarkItem(Component *pSender)
{
	const uint uMark = (uint)(uintptr_t)((MenuItem *)pSender)->Tag();
	if(uMark < this->Marks.Count())
	{
		this->Open(this->Marks.Page(uMark)->sUrl, NULL, OPEN_NEW);
	}
}

void BrowserForm::OnViewOpening(Component *pSender)
{
	this->pPicturesItem->SetChecked(this->Settings.bPictures);
	this->pStylesItem->SetChecked(this->Settings.bStyles);
}

//Both are only until the browser is closed, Settings.yaml has how it starts.
void BrowserForm::OnPictures(Component *pSender)
{
	this->Settings.bPictures = !this->Settings.bPictures;
	this->View.SetOptions(this->Settings.bPictures, this->Settings.bStyles);
	this->OnReload(NULL);
}

void BrowserForm::OnStyles(Component *pSender)
{
	this->Settings.bStyles = !this->Settings.bStyles;
	this->View.SetOptions(this->Settings.bPictures, this->Settings.bStyles);
	this->OnReload(NULL);
}

void BrowserForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
