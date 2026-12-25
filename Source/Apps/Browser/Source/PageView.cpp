////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_PAGEVIEW_CPP_
#define _BROWSER_PAGEVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PageView.h, but those of the forms of a page: they are in PageFields.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "PageView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The colors of a page that says nothing else. They are not of the theme: pages choose the color of a text and rely on a white background.
#define COLOR_PAGE			RGB(255, 255, 255)
#define COLOR_RULE			RGB(160, 160, 160)
#define COLOR_RULE_LIGHT	RGB(228, 228, 228)
#define COLOR_LINK			RGB(0, 0, 200)
#define COLOR_LINK_HOVER	RGB(200, 60, 0)
#define SCROLL_STEP			48		//Pixels of an arrow key.
#define WHEEL_LINE			16		//Pixels of each line that a step of the wheel scrolls.
#define MAX_SHEETS			32
#define MAX_PICTURES		500

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PageCanvas::PageCanvas(void)
{
	this->pView = NULL;
	this->pPressed = NULL;
	this->SetTabStop(true);
}

void PageCanvas::OnPaint(Painter *pPainter)
{
	this->pView->Paint(pPainter);
}

void PageCanvas::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Focus();
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->pPressed = this->pView->LinkAt(pMouse->iX, pMouse->iY);
	}
}

void PageCanvas::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		HTMLNODE *pLink = this->pView->LinkAt(pMouse->iX, pMouse->iY);
		const bool bSame = pLink && pLink == this->pPressed;
		this->pPressed = NULL;
		if(bSame)
		{
			this->pView->FollowLink(pLink);
		}
	}
}

void PageCanvas::OnMouseMove(const MOUSEEVENT *pMouse)
{
	this->pView->Hover(this->pView->LinkAt(pMouse->iX, pMouse->iY));
}

void PageCanvas::OnMouseLeave(void)
{
	this->pView->Hover(NULL);
}

bool PageCanvas::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	const int iMove = pMouse->iWheel * Application::Prefs()->WheelLines() * WHEEL_LINE;
	const bool bAcross = (pMouse->uModifiers & KEYMOD_SHIFT) != 0;
	this->pView->UserScroll(this->pView->iScrollX + (bAcross ? iMove : 0), this->pView->iScrollY + (bAcross ? 0 : iMove));
	return true;
}

bool PageCanvas::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
	{
		return false;
	}
	int iX = this->pView->iScrollX;
	int iY = this->pView->iScrollY;
	const int iPage = this->iHeight - SCROLL_STEP;
	switch(pKey->uKey)
	{
		case KEY_ARROWUP: iY -= SCROLL_STEP; break;
		case KEY_ARROWDOWN: iY += SCROLL_STEP; break;
		case KEY_ARROWLEFT: iX -= SCROLL_STEP; break;
		case KEY_ARROWRIGHT: iX += SCROLL_STEP; break;
		case KEY_PAGEUP: iY -= iPage; break;
		case KEY_PAGEDOWN: iY += iPage; break;
		case KEY_SPACE: iY += (pKey->uModifiers & KEYMOD_SHIFT) ? -iPage : iPage; break;
		case KEY_HOME: iY = 0; break;
		case KEY_END: iY = this->pView->Places.Height(); break;
		default: return false;
	}
	this->pView->UserScroll(iX, iY);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PageView::PageView(void) : HBar(false)
{
	this->pLoader = NULL;
	this->bPictures = true;
	this->bStyles = true;
	this->pDocument = NULL;
	this->sUrl[0] = '\0';
	this->sBase[0] = '\0';
	this->bLocal = false;
	this->bStylesChanged = false;
	this->bLayoutChanged = false;
	this->uBack = COLOR_PAGE;
	this->pPictures = NULL;
	this->iPictureCount = 0;
	this->pSheets = NULL;
	this->iSheetCount = 0;
	this->pFields = NULL;
	this->iFieldCount = 0;
	this->iScrollX = 0;
	this->iScrollY = 0;
	this->sAnchor[0] = '\0';
	this->pHover = NULL;
	this->sHover[0] = '\0';
	this->sTarget[0] = '\0';

	this->Canvas.pView = this;
	this->Canvas.SetBackColor(COLOR_PAGE);
	this->Add(&this->Canvas);
	this->VBar.SetSmallChange(SCROLL_STEP);
	this->VBar.Scroll.Add(this, &PageView::OnScrolled);
	this->Add(&this->VBar);
	this->HBar.SetSmallChange(SCROLL_STEP);
	this->HBar.Scroll.Add(this, &PageView::OnScrolled);
	this->HBar.SetVisible(false);
	this->Add(&this->HBar);
}

PageView::~PageView(void)
{
	this->Close();
}

void PageView::SetOptions(bool bPictures, bool bStyles)
{
	this->bPictures = bPictures;
	this->bStyles = bStyles;
}

void PageView::Close(void)
{
	this->pHover = NULL;
	this->sHover[0] = '\0';
	for(int iField = 0; iField < this->iFieldCount; iField++)
	{
		delete this->pFields[iField].pControl;
	}
	for(int iPicture = 0; iPicture < this->iPictureCount; iPicture++)
	{
		free(this->pPictures[iPicture].sUrl);
		delete this->pPictures[iPicture].pImage;
	}
	for(int iSheet = 0; iSheet < this->iSheetCount; iSheet++)
	{
		free(this->pSheets[iSheet].sText);
	}
	free(this->pFields);
	free(this->pPictures);
	free(this->pSheets);
	this->pFields = NULL;
	this->pPictures = NULL;
	this->pSheets = NULL;
	this->iFieldCount = this->iPictureCount = this->iSheetCount = 0;
	this->Styles.Clear();
	delete this->pDocument;
	this->pDocument = NULL;
}

void PageView::ShowHtml(const char *sUrl, const char *pHtml, uint uLength, const char *sCharset, bool bLocal)
{
	this->Close();
	CopyText(this->sUrl, sizeof(this->sUrl), sUrl);
	CopyText(this->sBase, sizeof(this->sBase), sUrl);
	this->bLocal = bLocal;
	this->iScrollX = this->iScrollY = 0;
	this->sAnchor[0] = '\0';
	this->pDocument = new HtmlDocument();
	if(this->pDocument->Parse(pHtml, uLength, sCharset))
	{
		if(*this->pDocument->BaseUrl() && !Url::Resolve(sUrl, this->pDocument->BaseUrl(), this->sBase))
		{
			CopyText(this->sBase, sizeof(this->sBase), sUrl);
		}
		this->FindResources();
		this->bStylesChanged = true;
	}
	else{
		delete this->pDocument;
		this->pDocument = NULL;
	}
	this->UpdateLayout();
	this->Canvas.Invalidate();
}

const char *PageView::Title(void)
{
	return this->pDocument ? this->pDocument->Title() : "";
}

bool PageView::ResolveLink(const char *sLink, char *sOut)
{
	return Url::Resolve(this->sBase, sLink, sOut);
}

//Everything on an encrypted page is encrypted too: an old "http:" link becomes "https:". Else somebody on the way could see what
//	the user reads, and change how it looks.
bool PageView::ResolveResource(const char *sLink, char *sOut)
{
	if(!this->ResolveLink(sLink, sOut))
	{
		return false;
	}
	if(Url::Is(this->sUrl, "https") && Url::Is(sOut, "http"))
	{
		const uint uLength = strlen(sOut);
		if(uLength + 2 > URL_MAX)
		{
			return false;
		}
		memmove(sOut + 5, sOut + 4, uLength - 3); //With the terminating null.
		sOut[4] = 's';
	}
	return Url::IsWeb(sOut) || (this->bLocal && Url::Is(sOut, "file"));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One more sheet, in the order of the page. sText is copied, sUrl is asked from the loader.
void PageView::AddSheet(const char *sText, const char *sUrl)
{
	SHEET *pNew = (this->iSheetCount < MAX_SHEETS) ? (SHEET *)realloc(this->pSheets, (this->iSheetCount + 1) * sizeof(SHEET)) : NULL;
	if(pNew)
	{
		this->pSheets = pNew;
		this->pSheets[this->iSheetCount].sText = sText ? CopyString(sText) : NULL;
		if(sUrl)
		{
			this->pLoader->Add(LOAD_STYLE, sUrl, NULL, this->bLocal, this->iSheetCount);
		}
		this->iSheetCount++;
	}
}

//The same picture is only loaded once.
int PageView::AddPicture(const char *sLink)
{
	char sFull[URL_MAX];
	if(!*sLink || !this->ResolveResource(sLink, sFull))
	{
		return -1;
	}
	for(int iPicture = 0; iPicture < this->iPictureCount; iPicture++)
	{
		if(strcmp(this->pPictures[iPicture].sUrl, sFull) == 0)
		{
			return iPicture;
		}
	}
	PICTURE *pNew = (this->iPictureCount < MAX_PICTURES) ? (PICTURE *)realloc(this->pPictures, (this->iPictureCount + 1) * sizeof(PICTURE)) : NULL;
	if(!pNew)
	{
		return -1;
	}
	this->pPictures = pNew;
	PICTURE *pPicture = &this->pPictures[this->iPictureCount];
	pPicture->pImage = NULL;
	pPicture->bDone = false;
	pPicture->sUrl = CopyString(sFull);
	if(!pPicture->sUrl)
	{
		return -1;
	}
	this->pLoader->Add(LOAD_IMAGE, sFull, NULL, this->bLocal, this->iPictureCount);
	return this->iPictureCount++;
}

//The style sheets and the pictures that the page needs.
void PageView::FindResources(void)
{
	for(int iPass = 0; iPass < 2; iPass++) //The styles are asked for first.
	{
		for(HTMLNODE *pNode = this->pDocument->Root(); pNode; pNode = HtmlDocument::Next(pNode, this->pDocument->Root()))
		{
			const char *sMedia = HtmlDocument::Attribute(pNode, "media");
			const bool bMedia = !sMedia || !*sMedia || InStrI("all", sMedia) >= 0 || (InStrI("screen", sMedia) >= 0 && IndexOf(sMedia, '(') < 0);
			if(iPass == 0 && this->bStyles && bMedia && pNode->uTag == TAG_STYLE)
			{
				this->AddSheet(pNode->sText, NULL);
			}
			else if(iPass == 0 && this->bStyles && bMedia && pNode->uTag == TAG_LINK)
			{
				const char *sRelation = HtmlDocument::Attribute(pNode, "rel");
				const char *sLink = HtmlDocument::Attribute(pNode, "href");
				char sFull[URL_MAX];
				if(sRelation && sLink && strcmpi(sRelation, "stylesheet") == 0 && this->ResolveResource(sLink, sFull))
				{
					this->AddSheet(NULL, sFull);
				}
			}
			else if(iPass == 1 && this->bPictures && pNode->uTag == TAG_IMG)
			{
				const char *sLink = HtmlDocument::Attribute(pNode, "src");
				pNode->iImage = sLink ? this->AddPicture(sLink) : -1;
			}
		}
	}
}

void PageView::ResourceDone(LOADJOB *pJob)
{
	const HttpResponse *pResponse = &pJob->Response;
	if(pJob->uKind == LOAD_STYLE && pJob->uIndex < (uint)this->iSheetCount)
	{
		if(!pResponse->Failed() && pResponse->uStatus < 400 && !this->pSheets[pJob->uIndex].sText)
		{
			this->pSheets[pJob->uIndex].sText = CopyString(pResponse->Body.Text());
			this->bStylesChanged = true;
		}
	}
	else if(pJob->uKind == LOAD_IMAGE && pJob->uIndex < (uint)this->iPictureCount && !this->pPictures[pJob->uIndex].bDone)
	{
		PICTURE *pPicture = &this->pPictures[pJob->uIndex];
		pPicture->bDone = true;
		pPicture->pImage = pJob->pImage;
		pJob->pImage = NULL;
		this->bLayoutChanged = this->bLayoutChanged || pPicture->pImage;
	}
}

void PageView::UpdateLayout(void)
{
	if(this->bStylesChanged)
	{
		this->bStylesChanged = false;
		this->ApplyStyles();
		this->bLayoutChanged = true;
	}
	if(this->bLayoutChanged)
	{
		this->bLayoutChanged = false;
		this->LayOut();
	}
}

void PageView::ApplyStyles(void)
{
	if(!this->pDocument)
	{
		return;
	}
	this->Styles.Clear();
	for(int iSheet = 0; iSheet < this->iSheetCount; iSheet++)
	{
		if(this->pSheets[iSheet].sText)
		{
			this->Styles.Add(this->pSheets[iSheet].sText);
		}
	}
	const char *sLink = HtmlDocument::Attribute(this->pDocument->Body(), "link");
	if(!this->Styles.Apply(this->pDocument, sLink ? StyleSheet::ParseColor(sLink, COLOR_LINK) : COLOR_LINK))
	{
		delete this->pDocument; //Without memory there is nothing to display.
		this->pDocument = NULL;
		return;
	}

	//The color of <body>, or of something around it, is that of the whole page.
	this->uBack = COLOR_PAGE;
	for(HTMLNODE *pNode = this->pDocument->Body(); pNode; pNode = pNode->pParent)
	{
		if(pNode->pStyle->uBack != NO_COLOR)
		{
			this->uBack = pNode->pStyle->uBack;
			break;
		}
	}
	this->Canvas.SetBackColor(this->uBack);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PageView::OnResize(void)
{
	this->LayOut();
	Control::OnResize();
}

//The places for the width that there is, then the scroll bars, the controls and the part that is displayed.
void PageView::LayOut(void)
{
	const int iWidth = Larger(this->iWidth - SCROLLBAR_SIZE, 1);
	if(this->pDocument && this->iWidth > 0)
	{
		this->Places.Run(this->pDocument, this, iWidth);
	}
	const bool bAcross = this->pDocument && this->Places.Width() > iWidth;
	const int iHeight = Larger(this->iHeight - (bAcross ? SCROLLBAR_SIZE : 0), 1);
	this->Canvas.SetBounds(0, 0, iWidth, iHeight);
	this->VBar.SetBounds(iWidth, 0, SCROLLBAR_SIZE, iHeight);
	this->HBar.SetBounds(0, iHeight, iWidth, SCROLLBAR_SIZE);
	this->HBar.SetVisible(bAcross);
	this->VBar.SetRange(this->pDocument ? this->Places.Height() : 0, iHeight);
	this->HBar.SetRange(this->pDocument ? this->Places.Width() : 0, iWidth);

	const int iAnchor = this->sAnchor[0] ? this->Places.FindAnchor(this->sAnchor) : -1;
	this->ScrollTo(this->iScrollX, (iAnchor >= 0) ? iAnchor : this->iScrollY);
	this->PlaceFields();
	this->Canvas.Invalidate();
}

void PageView::ScrollTo(int iX, int iY)
{
	const int iMostX = this->HBar.Maximum() - this->HBar.Page();
	const int iMostY = this->VBar.Maximum() - this->VBar.Page();
	iX = (iX > iMostX) ? iMostX : iX;
	iY = (iY > iMostY) ? iMostY : iY;
	iX = (iX < 0) ? 0 : iX;
	iY = (iY < 0) ? 0 : iY;
	this->HBar.SetValue(iX);
	this->VBar.SetValue(iY);
	if(iX != this->iScrollX || iY != this->iScrollY)
	{
		this->iScrollX = iX;
		this->iScrollY = iY;
		this->PlaceFields();
		this->Canvas.Invalidate();
	}
}

void PageView::UserScroll(int iX, int iY)
{
	this->sAnchor[0] = '\0';
	this->ScrollTo(iX, iY);
}

void PageView::OnScrolled(Component *pSender)
{
	this->UserScroll(this->HBar.Value(), this->VBar.Value());
}

void PageView::ScrollToAnchor(const char *sName)
{
	CopyText(this->sAnchor, sizeof(this->sAnchor), sName);
	const int iY = this->Places.FindAnchor(this->sAnchor);
	if(iY >= 0 || !*sName || strcmpi(sName, "top") == 0)
	{
		this->ScrollTo(0, (iY >= 0) ? iY : 0);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PageView::ImageSize(HTMLNODE *pNode, int *pWidth, int *pHeight)
{
	const Image *pImage = (pNode->iImage >= 0) ? this->pPictures[pNode->iImage].pImage : NULL;
	if(!pImage)
	{
		return false;
	}
	*pWidth = pImage->Width();
	*pHeight = pImage->Height();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HTMLNODE *PageView::LinkAt(int iX, int iY)
{
	iX += this->iScrollX;
	iY += this->iScrollY;
	for(int iItem = this->pDocument ? this->Places.Count() - 1 : -1; iItem >= 0; iItem--)
	{
		const LAYOUTITEM *pItem = this->Places.Item(iItem);
		if(pItem->pLink && iX >= pItem->iX && iX < pItem->iX + pItem->iWidth && iY >= pItem->iY && iY < pItem->iY + pItem->iHeight)
		{
			return pItem->pLink;
		}
	}
	return NULL;
}

//Where a link goes: the href of an <a>, the src of a frame.
static const char *LinkOf(HTMLNODE *pLink)
{
	const char *sLink = HtmlDocument::Attribute(pLink, pLink->uTag == TAG_A ? "href" : "src");
	return sLink ? sLink : "";
}

void PageView::Hover(HTMLNODE *pLink)
{
	if(pLink != this->pHover)
	{
		this->pHover = pLink;
		if(!pLink || !this->ResolveLink(LinkOf(pLink), this->sHover))
		{
			this->sHover[0] = '\0';
		}
		this->Canvas.Invalidate();
		this->HoverChanged.Raise(this);
	}
}

void PageView::FollowLink(HTMLNODE *pLink)
{
	if(this->ResolveLink(LinkOf(pLink), this->sTarget))
	{
		this->Post.Clear();
		this->LinkClicked.Raise(this);
	}
}

bool PageView::Refresh(uint *pSeconds, char *sOut)
{
	for(HTMLNODE *pNode = this->pDocument ? this->pDocument->Root() : NULL; pNode; pNode = HtmlDocument::Next(pNode, this->pDocument->Root()))
	{
		const char *sKind = (pNode->uTag == TAG_META) ? HtmlDocument::Attribute(pNode, "http-equiv") : NULL;
		const char *sContent = HtmlDocument::Attribute(pNode, "content");
		if(!sKind || !sContent || strcmpi(sKind, "refresh") != 0)
		{
			continue;
		}
		const int iUrl = InStrI("url=", sContent); //"5; url=next.html"
		if(iUrl < 0)
		{
			*pSeconds = atoi(sContent); //Only "5": the same page again.
			strcpy(sOut, this->PageUrl());
			return true;
		}
		TextBuffer Target;
		for(const char *pChar = sContent + iUrl + 4; *pChar; pChar++)
		{
			if(*pChar != '\'' && *pChar != '"')
			{
				Target.Add(*pChar);
			}
		}
		*pSeconds = atoi(sContent);
		return this->ResolveLink(Target.Text(), sOut);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PageView::PaintText(Painter *pPainter, const LAYOUTITEM *pItem, int iX, int iY)
{
	const STYLE *pStyle = pItem->pStyle;
	const int iScale = pItem->uScale;
	const bool bHover = pItem->pLink && pItem->pLink == this->pHover;
	const uint uColor = bHover ? COLOR_LINK_HOVER : pStyle->uColor;
	iY += pItem->iShift;
	if(pItem->uBack != NO_COLOR)
	{
		pPainter->FillRect(iX, iY, pItem->iWidth, pItem->iHeight, pItem->uBack);
	}
	char sPiece[129];
	for(int iDone = 0; iDone < pItem->iLength; )
	{
		int iLength = 0;
		for(; iLength < (int)sizeof(sPiece) - 1 && iDone + iLength < pItem->iLength; iLength++)
		{
			const char cChar = pItem->pText[iDone + iLength];
			sPiece[iLength] = (pStyle->uCase == CASE_UPPER) ? ToUpper(cChar) : (pStyle->uCase == CASE_LOWER) ? ToLower(cChar) : cChar;
		}
		sPiece[iLength] = '\0';
		const int iAt = iX + iDone * CHAR_WIDTH * iScale;
		for(int iBold = 0; iBold <= (pStyle->bBold ? 1 : 0); iBold++)
		{
			if(iScale > 1)
			{
				pPainter->DrawBiosTextScaled(iAt + iBold, iY, sPiece, uColor, iScale);
			}
			else{
				pPainter->DrawText(NULL, iAt + iBold, iY, sPiece, uColor, iLength);
			}
		}
		iDone += iLength;
	}
	if(pStyle->bUnderline || (bHover && pItem->pLink->uTag == TAG_A))
	{
		pPainter->FillRect(iX, iY + pItem->iHeight - iScale, pItem->iWidth, iScale, uColor);
	}
	if(pStyle->bStrike)
	{
		pPainter->FillRect(iX, iY + pItem->iHeight / 2, pItem->iWidth, iScale, uColor);
	}
}

//Without a style it is a line of one pixel, of the old border of tables.
void PageView::PaintBorder(Painter *pPainter, const LAYOUTITEM *pItem, int iX, int iY)
{
	const STYLE *pStyle = pItem->pStyle;
	if(!pStyle)
	{
		pPainter->DrawRect(iX, iY, pItem->iWidth, pItem->iHeight, COLOR_RULE);
		return;
	}
	pPainter->FillRect(iX, iY, pItem->iWidth, pStyle->uBorder[SIDE_TOP], pStyle->uBorderColor);
	pPainter->FillRect(iX, iY + pItem->iHeight - pStyle->uBorder[SIDE_BOTTOM], pItem->iWidth, pStyle->uBorder[SIDE_BOTTOM], pStyle->uBorderColor);
	pPainter->FillRect(iX, iY, pStyle->uBorder[SIDE_LEFT], pItem->iHeight, pStyle->uBorderColor);
	pPainter->FillRect(iX + pItem->iWidth - pStyle->uBorder[SIDE_RIGHT], iY, pStyle->uBorder[SIDE_RIGHT], pItem->iHeight, pStyle->uBorderColor);
}

void PageView::Paint(Painter *pPainter)
{
	const Rect rClip = pPainter->Clip();
	pPainter->FillRect(rClip, this->uBack);
	for(int iItem = 0; this->pDocument && iItem < this->Places.Count(); iItem++)
	{
		const LAYOUTITEM *pItem = this->Places.Item(iItem);
		const int iX = pItem->iX - this->iScrollX;
		const int iY = pItem->iY - this->iScrollY;
		if(iY > rClip.Bottom() + 8 || iY + pItem->iHeight < rClip.iY - 8 || iX > rClip.Right() || iX + pItem->iWidth < rClip.iX)
		{
			continue;
		}
		switch(pItem->uType)
		{
			case ITEM_TEXT:
				this->PaintText(pPainter, pItem, iX, iY);
				break;
			case ITEM_BOX:
				if(pItem->uBack != NO_COLOR)
				{
					pPainter->FillRect(iX, iY, pItem->iWidth, pItem->iHeight, pItem->uBack);
				}
				break;
			case ITEM_BORDER:
				this->PaintBorder(pPainter, pItem, iX, iY);
				break;
			case ITEM_RULE:
				pPainter->FillRect(iX, iY, pItem->iWidth, pItem->iHeight, COLOR_RULE);
				if(pItem->iHeight > 1)
				{
					pPainter->FillRect(iX, iY + pItem->iHeight - 1, pItem->iWidth, 1, COLOR_RULE_LIGHT);
				}
				break;
			case ITEM_IMAGE:
			{
				const Rect rPicture(iX, iY, pItem->iWidth, pItem->iHeight);
				const Image *pImage = (pItem->pNode->iImage >= 0) ? this->pPictures[pItem->pNode->iImage].pImage : NULL;
				if(pImage)
				{
					pPainter->DrawImage(rPicture, pImage);
				}
				else if(pItem->iWidth > 12 && pItem->iHeight > 12)
				{
					//Its place, with its text if there is room for it.
					const char *sText = HtmlDocument::Attribute(pItem->pNode, "alt");
					TextBuffer Text;
					Charset::UTF8ToFont(&Text, sText ? sText : "");
					pPainter->DrawRect(rPicture, COLOR_RULE);
					if(pItem->iHeight >= LINE_HEIGHT + 4)
					{
						pPainter->DrawTextFit(iX + 4, iY + 3, Text.Text(), pItem->pStyle->uColor, pItem->iWidth - 8);
					}
				}
				break;
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
