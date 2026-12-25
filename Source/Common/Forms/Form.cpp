////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FORM_CPP_
#define _FORMS_FORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Form.h: the frame, and sending the events of the form to the controls.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Form.h"
#include "MainMenu.h"
#include "StatusBar.h"

char MenuKeyLetter(uint uKey); //In Menu.cpp.
#include "Application.h"
#include "Menu.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What is at a place in the form.
#define HIT_NONE		0
#define HIT_CLIENT		1
#define HIT_CAPTION		2
#define HIT_MINIMIZE	3
#define HIT_MAXIMIZE	4
#define HIT_CLOSE		5
#define HIT_FRAME		6		//The frame of a form that can not be resized.
#define HIT_RESIZE		0x100	//With the sides that move: ANCHOR_*.

#define TITLE_BUTTON_WIDTH	34
#define SIZABLE_BORDER		4
#define CORNER_SIZE			16	//A corner of the frame resizes both ways.
#define DRAG_DISTANCE		5		//Pixels that an item moves before it is dragged.

//For SendMouse().
#define MOUSE_DOWN		1
#define MOUSE_UP		2
#define MOUSE_MOVE		3
#define MOUSE_WHEEL		4

static void HideDragLabel(void);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Form::Form(void)
{
	this->bForm = true;
	this->iDirty = 0;
	this->iWidth = 400;
	this->iHeight = 300;

	this->uBorder = FORMBORDER_SIZABLE;
	this->uLayer = 0;
	this->bDraggingFiles = false;
	this->bDragStarted = false;
	this->bCanMinimize = true;
	this->bCanMaximize = true;
	this->bCanClose = true;
	this->bShowInTaskbar = true;
	this->bCanActivate = true;
	this->bPlaced = false;
	this->iMinWidth = 3 * TITLE_BUTTON_WIDTH + 60;
	this->iMinHeight = FORM_TITLE_HEIGHT + 2 * SIZABLE_BORDER;

	this->uState = FORMSTATE_NORMAL;
	this->uStateBeforeMinimize = FORMSTATE_NORMAL;
	this->bActive = false;

	this->pFocus = NULL;
	this->pHover = NULL;
	this->pMouseOwner = NULL;
	this->pCapture = NULL;
	this->bCaptureLeft = false;
	this->bCaptureInside = false;
	this->iPressX = 0;
	this->iPressY = 0;
	this->bDragging = false;
	this->uDragButton = MOUSEBUTTON_LEFT;
	this->iDragX = 0;
	this->iDragY = 0;
	this->pDragSource = NULL;
	this->pDragTarget = NULL;
	this->uDragModifiers = 0;
	this->uDragEffect = DRAG_NONE;
	this->pAccept = NULL;
	this->pCancel = NULL;
	this->pLastClick = NULL;
	this->uLastClick = 0;
	this->iLastClickX = 0;
	this->iLastClickY = 0;
	this->pMainMenu = NULL;
	this->pStatusBar = NULL;
	this->pModal = NULL;
	this->iDialogResult = DIALOG_NONE;

	this->uFrameAction = HIT_NONE;
	this->uHotButton = HIT_NONE;
	this->uPressedButton = HIT_NONE;
	this->iGrabX = 0;
	this->iGrabY = 0;
	this->uLastTitleClick = 0;
	this->pNextForm = NULL;

	ApplicationLoop::AddForm(this);
}

Form::~Form(void)
{
	ApplicationLoop::RemoveForm(this);
	this->Surface.Destroy();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Form::SetMinimumSize(int iWidth, int iHeight)
{
	this->iMinWidth = iWidth;
	this->iMinHeight = iHeight;
	if(this->iWidth < iWidth || this->iHeight < iHeight)
	{
		this->SetSize(this->iWidth, this->iHeight); //SetBounds() makes it large enough.
	}
}

void Form::SetSize(int iWidth, int iHeight)
{
	const bool bPlaced = this->bPlaced;
	this->SetBounds(this->iX, this->iY, iWidth, iHeight);
	this->bPlaced = bPlaced;
}

void Form::SetClientSize(int iWidth, int iHeight)
{
	this->SetSize(iWidth + 2 * this->Border(), iHeight + 2 * this->Border() + this->TitleHeight());
}

void Form::CenterToScreen(void)
{
	if(Application::Initialize())
	{
		const int iX = (Application::DesktopWidth() - this->iWidth) / 2;
		const int iY = (Application::DesktopHeight() - this->iHeight) / 2;
		this->SetLocation((iX > 0) ? iX : 0, (iY > 0) ? iY : 0);
	}
}

int Form::Border(void)
{
	return (this->uBorder == FORMBORDER_SIZABLE) ? SIZABLE_BORDER : (this->uBorder == FORMBORDER_FIXED) ? 1 : 0;
}

int Form::TitleHeight(void)
{
	return (this->uBorder == FORMBORDER_NONE) ? 0 : FORM_TITLE_HEIGHT;
}

Rect Form::ClientRect(void)
{
	const int iBorder = this->Border();
	const int iTop = iBorder + this->TitleHeight();
	const int iWidth = this->iWidth - 2 * iBorder;
	const int iHeight = this->iHeight - iTop - iBorder;
	return Rect(iBorder, iTop, (iWidth > 0) ? iWidth : 0, (iHeight > 0) ? iHeight : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Form::SetBounds(int iX, int iY, int iWidth, int iHeight)
{
	iWidth = (iWidth < this->iMinWidth) ? this->iMinWidth : iWidth;
	iHeight = (iHeight < this->iMinHeight) ? this->iMinHeight : iHeight;
	this->bPlaced = true; //Also at 0, 0. SetSize() keeps it as it was.
	if(iX == this->iX && iY == this->iY && iWidth == this->iWidth && iHeight == this->iHeight)
	{
		return;
	}
	const bool bResized = (iWidth != this->iWidth || iHeight != this->iHeight);

	if(!this->IsOpen())
	{
		this->MoveTo(iX, iY, iWidth, iHeight);
		if(bResized)
		{
			this->OnResize();
		}
		return;
	}

	if(!bResized)
	{
		if(this->Surface.SetBounds(iX, iY, iWidth, iHeight))
		{
			this->MoveTo(iX, iY, iWidth, iHeight);
		}
		return;
	}

	if(!this->Surface.SetBounds(iX, iY, iWidth, iHeight))
	{
		return; //Not enough memory.
	}
	this->MoveTo(iX, iY, iWidth, iHeight);
	this->OnResize();
	this->InvalidateAll();
	this->Paint(); //At once: the kernel displays the new size when it is drawn.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Form::Show(void)
{
	if(this->IsOpen())
	{
		this->Activate();
		return true;
	}
	if(!Application::Initialize())
	{
		return false;
	}
	if(!this->bPlaced)
	{
		int iX;
		int iY;
		ApplicationLoop::NextPlace(&iX, &iY);
		//All of it above the taskbar, when it is not too large for that.
		SYSDESKTOPINFO Info;
		if(Desktop::GetInfo(&Info))
		{
			const int iLastX = Info.iWorkX + (int)Info.uWorkWidth - this->iWidth;
			const int iLastY = Info.iWorkY + (int)Info.uWorkHeight - this->iHeight;
			iX = (iX > iLastX) ? iLastX : iX;
			iY = (iY > iLastY) ? iLastY : iY;
			iX = (iX < Info.iWorkX) ? Info.iWorkX : iX;
			iY = (iY < Info.iWorkY) ? Info.iWorkY : iY;
		}
		this->MoveTo(iX, iY, this->iWidth, this->iHeight);
		this->bPlaced = true;
	}
	if(this->iWidth < this->iMinWidth || this->iHeight < this->iMinHeight)
	{
		this->SetSize(this->iWidth, this->iHeight);
	}

	const uint uFlags = this->uLayer | (this->bShowInTaskbar ? 0 : FORM_NOTASKBAR) | (this->bCanActivate ? 0 : FORM_NOACTIVATE);
	if(!this->Surface.Create(this->iX, this->iY, this->iWidth, this->iHeight, this->Text(), uFlags))
	{
		return false;
	}

	this->uState = FORMSTATE_NORMAL;
	if(!this->pFocus)
	{
		Control *pFirst = this->NextTabStop(NULL, true);
		if(pFirst)
		{
			this->SetFocusTo(pFirst);
		}
	}
	this->InvalidateAll();
	this->Paint();
	this->Surface.SetState(FORMSTATE_NORMAL); //Visible now, and active.
	return true;
}

void Form::Close(void)
{
	if(!this->IsOpen() || !this->OnClosing())
	{
		return;
	}
	ContextMenu::CloseAll(); //A menu belongs to the active form.

	if(this->bDragging)
	{
		HideDragLabel();
	}
	this->pHover = NULL;
	this->pCapture = NULL;
	this->bDragging = false;
	this->bDragStarted = false;
	this->pDragSource = NULL;
	this->pDragTarget = NULL;
	this->uFrameAction = HIT_NONE;
	this->uHotButton = HIT_NONE;
	this->uPressedButton = HIT_NONE;
	this->bActive = false;
	this->Surface.Destroy();
	this->iDirty = 0;
	this->OnClosed();
}

void Form::Activate(void)
{
	if(this->IsOpen())
	{
		if(this->uState == FORMSTATE_MINIMIZED)
		{
			this->Restore();
		}
		this->Surface.Activate();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Form::Minimize(void)
{
	if(!this->IsOpen() || this->uState == FORMSTATE_MINIMIZED)
	{
		return;
	}
	this->uStateBeforeMinimize = this->uState;
	this->uState = FORMSTATE_MINIMIZED;
	this->Surface.SetState(FORMSTATE_MINIMIZED);
}

void Form::Maximize(void)
{
	if(!this->IsOpen() || this->uState == FORMSTATE_MAXIMIZED)
	{
		return;
	}
	if(this->uState == FORMSTATE_NORMAL)
	{
		this->rRestore = this->Bounds();
	}
	this->uState = FORMSTATE_MAXIMIZED;
	this->Surface.SetState(FORMSTATE_MAXIMIZED);
	const Rect rWork = Application::WorkArea();
	this->SetBounds(rWork.iX, rWork.iY, rWork.iWidth, rWork.iHeight);
	this->Invalidate();
}

void Form::Restore(void)
{
	if(!this->IsOpen())
	{
		return;
	}
	if(this->uState == FORMSTATE_MINIMIZED)
	{
		this->uState = this->uStateBeforeMinimize;
		this->Surface.SetState(this->uState);
	}
	else if(this->uState == FORMSTATE_MAXIMIZED)
	{
		this->uState = FORMSTATE_NORMAL;
		this->Surface.SetState(FORMSTATE_NORMAL);
		this->SetBounds(this->rRestore.iX, this->rRestore.iY, this->rRestore.iWidth, this->rRestore.iHeight);
		this->Invalidate();
	}
}

//The owner of the desktop changed the state, for example the taskbar: the kernel already did.
void Form::HandleState(uint uState)
{
	if(uState == this->uState)
	{
		return;
	}
	if(uState == FORMSTATE_MINIMIZED)
	{
		this->uStateBeforeMinimize = this->uState;
		this->uState = FORMSTATE_MINIMIZED;
	}
	else if(uState == FORMSTATE_NORMAL && this->uState == FORMSTATE_MINIMIZED)
	{
		this->uState = FORMSTATE_NORMAL;
		if(this->uStateBeforeMinimize == FORMSTATE_MAXIMIZED)
		{
			this->uState = FORMSTATE_MAXIMIZED;
			this->Surface.SetState(FORMSTATE_MAXIMIZED);
		}
	}
	else if(uState == FORMSTATE_NORMAL)
	{
		this->uState = FORMSTATE_NORMAL;
		this->SetBounds(this->rRestore.iX, this->rRestore.iY, this->rRestore.iWidth, this->rRestore.iHeight);
	}
	else if(uState == FORMSTATE_MAXIMIZED)
	{
		if(this->uState == FORMSTATE_NORMAL)
		{
			this->rRestore = this->Bounds();
		}
		this->uState = FORMSTATE_MAXIMIZED;
		const Rect rWork = Application::WorkArea();
		this->SetBounds(rWork.iX, rWork.iY, rWork.iWidth, rWork.iHeight);
	}
	this->Invalidate();
}

void Form::SetActive(bool bActive)
{
	if(bActive == this->bActive)
	{
		return;
	}
	this->bActive = bActive;
	this->Invalidate(Rect(0, 0, this->iWidth, this->Border() + this->TitleHeight()));
	if(this->pFocus)
	{
		this->pFocus->Invalidate(); //It displays the focus only while the form is active.
	}
	if(bActive)
	{
		this->Activated.Raise(this);
	}
	else{
		this->Deactivated.Raise(this);
	}
}

bool Form::IsBusy(void)
{
	return (this->pModal && this->pModal->IsOpen()) || this->bDragging || ApplicationLoop::OpenMenuOwner() == this || ApplicationLoop::PopupOwner() == this;
}

bool Form::IsDrawnActive(void)
{
	return this->bActive || ApplicationLoop::OpenMenuOwner() == this || ApplicationLoop::PopupOwner() == this;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Form::SetMainMenu(MainMenu *pMenu)
{
	this->pMainMenu = pMenu;
	if(pMenu)
	{
		if(pMenu->Parent() != this)
		{
			this->Add(pMenu);
		}
		pMenu->SetBounds(0, 0, this->ClientWidth(), pMenu->Height());
		pMenu->SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);
	}
}

void Form::SetStatusBar(StatusBar *pBar)
{
	this->pStatusBar = pBar;
	if(pBar)
	{
		if(pBar->Parent() != this)
		{
			this->Add(pBar);
		}
		pBar->SetBounds(0, this->ClientHeight() - pBar->Height(), this->ClientWidth(), pBar->Height());
		pBar->SetAnchor(ANCHOR_LEFT | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	}
}

Rect Form::ContentRect(void)
{
	const int iTop = (this->pMainMenu && this->pMainMenu->Visible()) ? this->pMainMenu->Height() : 0;
	const int iBottom = (this->pStatusBar && this->pStatusBar->Visible()) ? this->pStatusBar->Height() : 0;
	const int iHeight = this->ClientHeight() - iTop - iBottom;
	return Rect(0, iTop, this->ClientWidth(), (iHeight > 0) ? iHeight : 0);
}

int Form::ShowDialog(Form *pOwner)
{
	this->iDialogResult = DIALOG_CANCEL;
	if(pOwner && pOwner->IsOpen() && !this->IsOpen())
	{
		int iX = pOwner->iX + (pOwner->iWidth - this->iWidth) / 2;
		int iY = pOwner->iY + (pOwner->iHeight - this->iHeight) / 3;
		const Rect rWork = Application::WorkArea();
		iX = (iX + this->iWidth > rWork.Right()) ? rWork.Right() - this->iWidth : iX;
		iY = (iY + this->iHeight > rWork.Bottom()) ? rWork.Bottom() - this->iHeight : iY;
		this->SetLocation((iX > rWork.iX) ? iX : rWork.iX, (iY > rWork.iY) ? iY : rWork.iY);
	}
	if(!this->Show())
	{
		return DIALOG_CANCEL;
	}
	Form *pOldModal = pOwner ? pOwner->pModal : NULL;
	if(pOwner)
	{
		pOwner->pModal = this;
	}
	while(this->IsOpen())
	{
		if(!ApplicationLoop::HandleOne() || ApplicationLoop::IsExiting())
		{
			Application::Exit(); //CTRL+C or Exit(): the process exits, after this dialog.
			this->Close();
			this->iDialogResult = DIALOG_CANCEL;
			break;
		}
	}
	if(pOwner)
	{
		pOwner->pModal = pOldModal;
		if(pOwner->IsOpen() && !ApplicationLoop::IsExiting())
		{
			pOwner->Activate();
		}
	}
	return this->iDialogResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Form::OnClosing(void)
{
	return true;
}

void Form::OnClosed(void)
{
	this->Closed.Raise(this);
}

void Form::OnMenuKey(void)
{
}

void Form::OnDesktopChanged(uint uForm)
{
}

//Moves the bounds so that they are in the work area. One that can be resized becomes smaller when it is too large.
Rect Form::FitIn(const Rect &rWork, const Rect &rBounds)
{
	Rect rFit = rBounds;
	if(this->uBorder == FORMBORDER_SIZABLE)
	{
		rFit.iWidth = (rFit.iWidth > rWork.iWidth) ? rWork.iWidth : rFit.iWidth;
		rFit.iHeight = (rFit.iHeight > rWork.iHeight) ? rWork.iHeight : rFit.iHeight;
		rFit.iWidth = (rFit.iWidth < this->iMinWidth) ? this->iMinWidth : rFit.iWidth;
		rFit.iHeight = (rFit.iHeight < this->iMinHeight) ? this->iMinHeight : rFit.iHeight;
	}
	const int iRight = rWork.iX + rWork.iWidth - rFit.iWidth;
	const int iBottom = rWork.iY + rWork.iHeight - rFit.iHeight;
	rFit.iX = (rFit.iX > iRight) ? iRight : rFit.iX;
	rFit.iY = (rFit.iY > iBottom) ? iBottom : rFit.iY;
	rFit.iX = (rFit.iX < rWork.iX) ? rWork.iX : rFit.iX;
	rFit.iY = (rFit.iY < rWork.iY) ? rWork.iY : rFit.iY; //The title bar has to be there, more than the rest.
	return rFit;
}

void Form::OnScreenSize(void)
{
	const Rect rWork = Application::WorkArea();
	const uint uShown = (this->uState == FORMSTATE_MINIMIZED) ? this->uStateBeforeMinimize : this->uState;
	if(uShown == FORMSTATE_MAXIMIZED)
	{
		this->rRestore = this->FitIn(rWork, this->rRestore);
		this->SetBounds(rWork.iX, rWork.iY, rWork.iWidth, rWork.iHeight);
		return;
	}
	const Rect rFit = this->FitIn(rWork, this->Bounds());
	this->SetBounds(rFit.iX, rFit.iY, rFit.iWidth, rFit.iHeight);
}

void Form::OnConsoleChanged(uint uProcessId)
{
}

void Form::OnTextChanged(void)
{
	if(this->IsOpen())
	{
		this->Surface.SetTitle(this->Text());
	}
	Control::OnTextChanged();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Form::OnFontChanged(void)
{
	this->Invalidate();
	this->Resize.Raise(this);
}

static int Pixels(const Rect &rArea)
{
	return rArea.iWidth * rArea.iHeight;
}

//Remembers what to draw. Two changes far from each other stay apart, so that nothing between them is drawn. They become one when that
//	costs no more pixels than both, or when there is no room for another one: then with the one that grows the least.
void Form::InvalidateForm(const Rect &rArea)
{
	Rect rNew = rArea.Intersect(Rect(0, 0, this->iWidth, this->iHeight));
	if(rNew.IsEmpty())
	{
		return;
	}
	for(;;)
	{
		int iBest = -1;
		int iLeast = 0;
		for(int iArea = 0; iArea < this->iDirty; iArea++)
		{
			const int iMore = Pixels(this->rDirty[iArea].Union(rNew)) - Pixels(this->rDirty[iArea]) - Pixels(rNew);
			if(iBest < 0 || iMore < iLeast)
			{
				iBest = iArea;
				iLeast = iMore;
			}
		}
		if(iBest < 0 || (iLeast > 0 && this->iDirty < FORM_DIRTY_AREAS))
		{
			break;
		}
		rNew = rNew.Union(this->rDirty[iBest]);
		this->rDirty[iBest] = this->rDirty[--this->iDirty]; //The larger one can touch others now: look again.
	}
	this->rDirty[this->iDirty++] = rNew;
}

void Form::InvalidateAll(void)
{
	this->rDirty[0] = Rect(0, 0, this->iWidth, this->iHeight);
	this->iDirty = 1;
}

void Form::Paint(void)
{
	//A copy, because a control can invalidate something while it is drawn: that is for the next time.
	Rect rAreas[FORM_DIRTY_AREAS];
	const int iAreas = this->iDirty;
	for(int iArea = 0; iArea < iAreas; iArea++)
	{
		rAreas[iArea] = this->rDirty[iArea].Intersect(Rect(0, 0, this->iWidth, this->iHeight));
	}
	this->iDirty = 0;
	if(!this->IsOpen())
	{
		return;
	}
	for(int iArea = 0; iArea < iAreas; iArea++)
	{
		const Rect rArea = rAreas[iArea];
		if(!rArea.IsEmpty())
		{
			Painter Paint(this->Surface.Pixels(), this->iWidth, this->iHeight);
			Control::Paint(&Paint, rArea);
			this->Surface.Draw(rArea.iX, rArea.iY, rArea.iWidth, rArea.iHeight);
		}
	}
}

void Form::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(this->ClientRect(), this->BackColor());
	this->PaintFrame(pPainter);
}

void Form::PaintFrame(Painter *pPainter)
{
	if(this->uBorder == FORMBORDER_NONE)
	{
		return;
	}
	const int iBorder = this->Border();
	const bool bActive = this->IsDrawnActive();

	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_FRAME);
	if(iBorder > 1)
	{
		pPainter->FillRect(1, 1, this->iWidth - 2, iBorder - 1, COLOR_FACE);
		pPainter->FillRect(1, this->iHeight - iBorder, this->iWidth - 2, iBorder - 1, COLOR_FACE);
		pPainter->FillRect(1, 1, iBorder - 1, this->iHeight - 2, COLOR_FACE);
		pPainter->FillRect(this->iWidth - iBorder, 1, iBorder - 1, this->iHeight - 2, COLOR_FACE);
	}

	const Rect rTitle(iBorder, iBorder, this->iWidth - 2 * iBorder, FORM_TITLE_HEIGHT);
	pPainter->FillRect(rTitle, bActive ? COLOR_TITLE : COLOR_TITLE_INACTIVE);

	int iTextRight = rTitle.Right();
	const uint uButtons[] = { HIT_CLOSE, HIT_MAXIMIZE, HIT_MINIMIZE };
	for(int iButton = 0; iButton < 3; iButton++)
	{
		const Rect rButton = this->TitleButton(uButtons[iButton]);
		if(!rButton.IsEmpty())
		{
			this->PaintTitleButton(pPainter, uButtons[iButton]);
			iTextRight = rButton.iX;
		}
	}
	pPainter->DrawTextFit(rTitle.iX + 8, rTitle.iY + (FORM_TITLE_HEIGHT - Painter::LineHeight()) / 2, this->Text(),
		bActive ? COLOR_TITLE_TEXT : COLOR_TITLE_INACTIVE_TEXT, iTextRight - rTitle.iX - 16);
}

Rect Form::TitleButton(uint uHit)
{
	if(this->uBorder == FORMBORDER_NONE)
	{
		return Rect();
	}
	const int iBorder = this->Border();
	int iRight = this->iWidth - iBorder;
	const uint uButtons[] = { HIT_CLOSE, HIT_MAXIMIZE, HIT_MINIMIZE };
	const bool bShown[] = { this->bCanClose, this->bCanMaximize, this->bCanMinimize };
	for(int iButton = 0; iButton < 3; iButton++)
	{
		if(!bShown[iButton])
		{
			continue;
		}
		if(uButtons[iButton] == uHit)
		{
			return Rect(iRight - TITLE_BUTTON_WIDTH, iBorder, TITLE_BUTTON_WIDTH, FORM_TITLE_HEIGHT);
		}
		iRight -= TITLE_BUTTON_WIDTH;
	}
	return Rect();
}

void Form::PaintTitleButton(Painter *pPainter, uint uHit)
{
	const Rect rButton = this->TitleButton(uHit);
	const bool bActive = this->IsDrawnActive();
	const bool bHot = (this->uHotButton == uHit);
	const bool bPressed = bHot && (this->uPressedButton == uHit);

	uint uBack = bActive ? COLOR_TITLE : COLOR_TITLE_INACTIVE;
	if(bPressed)
	{
		uBack = (uHit == HIT_CLOSE) ? COLOR_CLOSE_PRESSED : COLOR_TITLE_PRESSED;
	}
	else if(bHot)
	{
		uBack = (uHit == HIT_CLOSE) ? COLOR_CLOSE_HOT : COLOR_TITLE_HOT;
	}
	const uint uGlyph = (bActive || bHot) ? COLOR_TITLE_TEXT : COLOR_TITLE_INACTIVE_TEXT;
	pPainter->FillRect(rButton, uBack);

	const int iX = rButton.iX + rButton.iWidth / 2;
	const int iY = rButton.iY + rButton.iHeight / 2;
	if(uHit == HIT_MINIMIZE)
	{
		pPainter->FillRect(iX - 5, iY + 3, 10, 1, uGlyph);
	}
	else if(uHit == HIT_MAXIMIZE && this->uState == FORMSTATE_MAXIMIZED)
	{
		pPainter->DrawRect(iX - 3, iY - 5, 8, 8, uGlyph);
		pPainter->FillRect(iX - 5, iY - 3, 8, 8, uBack);
		pPainter->DrawRect(iX - 5, iY - 3, 8, 8, uGlyph);
	}
	else if(uHit == HIT_MAXIMIZE)
	{
		pPainter->DrawRect(iX - 5, iY - 5, 10, 10, uGlyph);
	}
	else if(uHit == HIT_CLOSE)
	{
		pPainter->DrawLine(iX - 5, iY - 5, iX + 4, iY + 4, uGlyph);
		pPainter->DrawLine(iX + 4, iY - 5, iX - 5, iY + 4, uGlyph);
	}
}

void Form::SetHotButton(uint uHit)
{
	if(uHit != this->uHotButton)
	{
		this->Invalidate(this->TitleButton(this->uHotButton));
		this->uHotButton = uHit;
		this->Invalidate(this->TitleButton(uHit));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Form::HitTest(int iX, int iY)
{
	if(this->uBorder == FORMBORDER_NONE)
	{
		return HIT_CLIENT;
	}
	const int iBorder = this->Border();

	if(this->uBorder == FORMBORDER_SIZABLE && this->uState != FORMSTATE_MAXIMIZED)
	{
		uint uSides = 0;
		uSides |= (iX < iBorder) ? ANCHOR_LEFT : 0;
		uSides |= (iX >= this->iWidth - iBorder) ? ANCHOR_RIGHT : 0;
		uSides |= (iY < iBorder) ? ANCHOR_TOP : 0;
		uSides |= (iY >= this->iHeight - iBorder) ? ANCHOR_BOTTOM : 0;
		if(uSides & (ANCHOR_LEFT | ANCHOR_RIGHT))
		{
			uSides |= (iY < CORNER_SIZE) ? ANCHOR_TOP : (iY >= this->iHeight - CORNER_SIZE) ? ANCHOR_BOTTOM : 0;
		}
		if(uSides & (ANCHOR_TOP | ANCHOR_BOTTOM))
		{
			uSides |= (iX < CORNER_SIZE) ? ANCHOR_LEFT : (iX >= this->iWidth - CORNER_SIZE) ? ANCHOR_RIGHT : 0;
		}
		if(uSides)
		{
			return HIT_RESIZE | uSides;
		}
	}

	const uint uButtons[] = { HIT_CLOSE, HIT_MAXIMIZE, HIT_MINIMIZE };
	for(int iButton = 0; iButton < 3; iButton++)
	{
		if(this->TitleButton(uButtons[iButton]).Contains(iX, iY))
		{
			return uButtons[iButton];
		}
	}
	if(Rect(iBorder, iBorder, this->iWidth - 2 * iBorder, FORM_TITLE_HEIGHT).Contains(iX, iY))
	{
		return HIT_CAPTION;
	}
	return this->ClientRect().Contains(iX, iY) ? HIT_CLIENT : HIT_FRAME;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Form::HandleEvent(const FORMEVENT *pEvent)
{
	//While a dialog of it is open, nothing can be dropped on it, and a click or a key brings the dialog to the front instead.
	if(this->pModal && this->pModal->IsOpen() && (pEvent->uType == FORMEVENT_DRAG || pEvent->uType == FORMEVENT_DROP))
	{
		return;
	}
	if(this->pModal && this->pModal->IsOpen() && (pEvent->uType == FORMEVENT_MOUSE || pEvent->uType == FORMEVENT_KEY))
	{
		if(pEvent->uType == FORMEVENT_KEY || (pEvent->Mouse.uChanged & pEvent->Mouse.uButtons))
		{
			this->pModal->Activate();
		}
		return;
	}
	switch(pEvent->uType)
	{
		case FORMEVENT_MOUSE:
			this->HandleMouse(pEvent);
			break;
		case FORMEVENT_MOUSELEAVE:
			if(!this->pCapture && this->pHover)
			{
				Control *pOld = this->pHover;
				this->pHover = NULL;
				pOld->OnMouseLeave();
			}
			if(this->uFrameAction == HIT_NONE)
			{
				this->SetHotButton(HIT_NONE);
			}
			break;
		case FORMEVENT_KEY:
			this->HandleKey(&pEvent->Key);
			break;
		case FORMEVENT_ACTIVATED:
			this->SetActive(true);
			break;
		case FORMEVENT_DEACTIVATED:
			this->SetActive(false);
			break;
		case FORMEVENT_SCREENSIZE:
			this->OnScreenSize();
			break;
		case FORMEVENT_STATE:
			this->HandleState(pEvent->uData);
			break;
		case FORMEVENT_DRAG:
		case FORMEVENT_DROP:
		case FORMEVENT_DRAGLEAVE:
		case FORMEVENT_DRAGEND:
			this->HandleDrag(pEvent);
			break;
		case FORMEVENT_CLOSE:
			if(!(this->pModal && this->pModal->IsOpen())) //Its dialog got one too.
			{
				this->Close();
			}
			break;
	}
}

void Form::DoDragDrop(Control *pSource)
{
	if(!this->pCapture || !pSource || pSource->FindForm() != this)
	{
		return; //Only while a button is down.
	}
	ContextMenu::CloseAll();
	this->bDragging = true;
	this->bDraggingFiles = false;
	this->pDragSource = pSource;
	this->pDragTarget = NULL;
	this->uDragEffect = DRAG_NONE;
}

void Form::DoDragFiles(Control *pSource, const char *const *sPaths, uint uCount)
{
	if(!this->pCapture || !pSource || pSource->FindForm() != this || !Desktop::StartDrag(this->Surface.Handle(), sPaths, uCount, this->uDragButton))
	{
		return;
	}
	this->DoDragDrop(pSource);
	this->bDraggingFiles = true;
	this->bDragStarted = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The files that are dragged, and the text at the pointer. One of each for all forms of the application.

static char **gDragFiles;
static uint gDragFileCount;
static uint gDragId;		//The drag that they are of.

class DragLabel : public Form {
public:
	DragLabel(void)
	{
		this->SetBorderStyle(FORMBORDER_NONE);
		this->SetShowInTaskbar(false);
		this->SetCanActivate(false);
		this->SetLayer(FORM_TOPMOST | FORM_NOMOUSE);
		this->SetMinimumSize(1, 1);
		this->SetBackColor(COLOR_CONTENT);
	}

	void ShowAt(int iX, int iY)
	{
		//Below the pointer, and on the screen.
		const int iWidth = Painter::TextWidth(this->Text()) + 12;
		const int iHeight = Painter::LineHeight() + 6;
		iX += 14;
		iY += 20;
		iX = (iX + iWidth > Application::DesktopWidth()) ? Application::DesktopWidth() - iWidth : iX;
		iY = (iY + iHeight > Application::DesktopHeight()) ? iY - iHeight - 24 : iY;
		this->SetBounds(iX, iY, iWidth, iHeight);
		if(!this->IsOpen())
		{
			(void)this->Show();
		}
	}

protected:
	virtual void OnPaint(Painter *pPainter)
	{
		pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_CONTENT);
		pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
		pPainter->DrawText(6, 3, this->Text(), COLOR_TEXT);
	}
};

static DragLabel *gDragLabel;		//Made when it is needed, and never destroyed.

static void HideDragLabel(void)
{
	if(gDragLabel && gDragLabel->IsOpen())
	{
		gDragLabel->Close();
	}
}

void Form::SetDragText(const char *sText)
{
	if(!gDragLabel)
	{
		gDragLabel = new DragLabel();
	}
	if(strcmp(gDragLabel->Text(), sText) != 0)
	{
		gDragLabel->SetText(sText);
		gDragLabel->Invalidate();
	}
}

uint Form::DragFileCount(void)
{
	return this->bDraggingFiles ? gDragFileCount : 0;
}

const char *const *Form::DragFiles(void)
{
	return gDragFiles;
}

//While files are dragged, this comes instead of the mouse. The form can be the one that they are dragged from, or any other.
void Form::HandleDrag(const FORMEVENT *pEvent)
{
	if(pEvent->uType == FORMEVENT_DRAGEND)
	{
		this->bDragStarted = false;
		if(this->bDragging && this->bDraggingFiles)
		{
			this->EndDrag(false);
		}
		return;
	}
	if(pEvent->uType == FORMEVENT_DRAGLEAVE)
	{
		if(this->bDragging && this->bDraggingFiles)
		{
			this->LeaveDragTarget();
			this->bDragging = this->bDragStarted; //The one that they come from waits for the end.
		}
		return;
	}
	if(pEvent->uData != gDragId)
	{
		free(gDragFiles);
		gDragFiles = Desktop::GetDrag(pEvent->uData, &gDragFileCount);
		gDragId = pEvent->uData;
	}
	if(!this->bDragging)
	{
		ContextMenu::CloseAll();
		this->bDragging = true;
		this->pDragSource = NULL;
		this->pDragTarget = NULL;
	}
	this->bDraggingFiles = true;
	this->uDragButton = pEvent->Mouse.uChanged;
	this->DragTo(&pEvent->Mouse);
	if(pEvent->uType == FORMEVENT_DROP)
	{
		this->bDragStarted = false;
		this->EndDrag(true);
	}
}

void Form::DragTo(const MOUSEEVENT *pMouse)
{
	this->uDragModifiers = pMouse->uModifiers;
	Control *pUnder = (this->HitTest(pMouse->iX, pMouse->iY) == HIT_CLIENT) ? this->ChildAt(pMouse->iX, pMouse->iY) : NULL;
	while(pUnder && !((this->bDraggingFiles ? pUnder->bAllowDropFiles : pUnder->bAllowDrop) && pUnder->Enabled()))
	{
		pUnder = pUnder->pParent;
	}
	if(pUnder != this->pDragTarget)
	{
		this->LeaveDragTarget();
	}
	this->pDragTarget = pUnder;
	this->uDragEffect = DRAG_NONE;
	if(pUnder)
	{
		this->SetDragText("");
		this->iDragX = pMouse->iX - pUnder->FormX();
		this->iDragY = pMouse->iY - pUnder->FormY();
		pUnder->OnDragOver(this->iDragX, this->iDragY);
		pUnder->DragOver.Raise(pUnder);
		pUnder->Invalidate();
		if(this->uDragEffect != DRAG_NONE && gDragLabel->Text()[0])
		{
			gDragLabel->ShowAt(this->iX + pMouse->iX, this->iY + pMouse->iY);
		}
		else{
			HideDragLabel();
		}
	}
}

//What is dragged is not over a control any more.
void Form::LeaveDragTarget(void)
{
	Control *pOld = this->pDragTarget;
	HideDragLabel();
	if(pOld)
	{
		this->pDragTarget = NULL;
		this->uDragEffect = DRAG_NONE;
		pOld->OnDragLeave();
		pOld->Invalidate();
		pOld->DragLeave.Raise(pOld);
	}
}

void Form::EndDrag(bool bDrop)
{
	Control *pTarget = this->pDragTarget;
	Control *pSource = this->pDragSource;
	const uint uEffect = bDrop ? this->uDragEffect : DRAG_NONE;
	HideDragLabel();

	//The button is up: the source gets it, but no click.
	this->bDragging = false;
	if(this->pCapture)
	{
		MOUSEEVENT Mouse;
		memset(&Mouse, 0, sizeof(Mouse));
		Mouse.iX = this->iPressX;
		Mouse.iY = this->iPressY;
		Mouse.uChanged = this->uDragButton;
		Control *pControl = this->pCapture;
		this->pCapture = NULL;
		this->bCaptureLeft = false;
		this->SendMouse(pControl, &Mouse, MOUSE_UP);
		pControl->Invalidate();
	}
	if(pTarget)
	{
		//DragDrop first: the target still knows the item under the mouse.
		if(uEffect != DRAG_NONE)
		{
			this->uDragEffect = uEffect;
			this->Activate();	//The files can come from another form.
			pTarget->DragDrop.Raise(pTarget);
		}
		if(this->pDragTarget == pTarget && this->pDragSource == pSource) //A handler may have removed them.
		{
			this->pDragTarget = NULL;
			pTarget->OnDragLeave();
			pTarget->Invalidate();
			pTarget->DragLeave.Raise(pTarget);
		}
	}
	this->pDragSource = NULL;
	this->uDragEffect = DRAG_NONE;
}

bool Form::SendMouse(Control *pControl, const MOUSEEVENT *pMouse, uint uWhat)
{
	MOUSEEVENT Mouse = *pMouse;
	Mouse.iX -= pControl->FormX();
	Mouse.iY -= pControl->FormY();
	switch(uWhat)
	{
		case MOUSE_DOWN:
			pControl->OnMouseDown(&Mouse);
			break;
		case MOUSE_UP:
			pControl->OnMouseUp(&Mouse);
			break;
		case MOUSE_MOVE:
			pControl->OnMouseMove(&Mouse);
			break;
		case MOUSE_WHEEL:
			return pControl->OnMouseWheel(&Mouse);
	}
	return true;
}

void Form::HandleMouse(const FORMEVENT *pEvent)
{
	const MOUSEEVENT *pMouse = &pEvent->Mouse;
	const uint uPressed = pMouse->uChanged & pMouse->uButtons;
	const uint uReleased = pMouse->uChanged & ~pMouse->uButtons;

	if(this->bDragStarted)
	{
		if(pMouse->uButtons)
		{
			return; //It was sent before the drag started.
		}
		this->bDragStarted = false;
		this->EndDrag(false);
	}

	//The title bar or the frame is being dragged, or a title bar button is held down.
	if(this->uFrameAction != HIT_NONE)
	{
		const int iDeltaX = pEvent->iScreenX - this->iGrabX;
		const int iDeltaY = pEvent->iScreenY - this->iGrabY;
		if(this->uFrameAction == HIT_CAPTION)
		{
			this->SetLocation(this->rGrab.iX + iDeltaX, this->rGrab.iY + iDeltaY);
		}
		else if(this->uFrameAction & HIT_RESIZE)
		{
			Rect rNew = this->rGrab;
			if(this->uFrameAction & ANCHOR_LEFT)
			{
				rNew.iWidth = this->rGrab.iWidth - iDeltaX;
				rNew.iWidth = (rNew.iWidth < this->iMinWidth) ? this->iMinWidth : rNew.iWidth;
				rNew.iX = this->rGrab.Right() - rNew.iWidth;
			}
			if(this->uFrameAction & ANCHOR_RIGHT)
			{
				rNew.iWidth = this->rGrab.iWidth + iDeltaX;
			}
			if(this->uFrameAction & ANCHOR_TOP)
			{
				rNew.iHeight = this->rGrab.iHeight - iDeltaY;
				rNew.iHeight = (rNew.iHeight < this->iMinHeight) ? this->iMinHeight : rNew.iHeight;
				rNew.iY = this->rGrab.Bottom() - rNew.iHeight;
			}
			if(this->uFrameAction & ANCHOR_BOTTOM)
			{
				rNew.iHeight = this->rGrab.iHeight + iDeltaY;
			}
			this->SetBounds(rNew.iX, rNew.iY, rNew.iWidth, rNew.iHeight);
		}
		else{
			const bool bInside = this->TitleButton(this->uFrameAction).Contains(pMouse->iX, pMouse->iY);
			this->SetHotButton(bInside ? this->uFrameAction : HIT_NONE);
			if(uReleased & MOUSEBUTTON_LEFT)
			{
				const uint uButton = this->uFrameAction;
				this->uFrameAction = HIT_NONE;
				this->uPressedButton = HIT_NONE;
				this->Invalidate(this->TitleButton(uButton));
				if(bInside && uButton == HIT_CLOSE)
				{
					this->Close();
				}
				else if(bInside && uButton == HIT_MINIMIZE)
				{
					this->SetHotButton(HIT_NONE);
					this->Minimize();
				}
				else if(bInside && uButton == HIT_MAXIMIZE)
				{
					this->SetHotButton(HIT_NONE);
					(this->uState == FORMSTATE_MAXIMIZED) ? this->Restore() : this->Maximize();
				}
				return;
			}
		}
		if(uReleased & MOUSEBUTTON_LEFT)
		{
			this->uFrameAction = HIT_NONE;
		}
		return;
	}

	//Dragging: the control under the mouse gets DragOver, and DragDrop when the button is released.
	if(this->bDragging)
	{
		if(uReleased & this->uDragButton)
		{
			this->EndDrag(true);
		}
		else{
			this->DragTo(pMouse);
		}
		return;
	}

	const uint uHit = (this->pCapture || this->pMouseOwner) ? HIT_CLIENT : this->HitTest(pMouse->iX, pMouse->iY);

	//A press on the title bar or the frame.
	if(uPressed && uHit != HIT_CLIENT)
	{
		if(!(uPressed & MOUSEBUTTON_LEFT))
		{
			return;
		}
		if(uHit == HIT_CAPTION)
		{
			const uint uNow = GetTickCount();
			if(this->bCanMaximize && this->uLastTitleClick && uNow - this->uLastTitleClick < Application::Prefs()->DoubleClickTime())
			{
				this->uLastTitleClick = 0;
				(this->uState == FORMSTATE_MAXIMIZED) ? this->Restore() : this->Maximize();
				return;
			}
			this->uLastTitleClick = uNow;
			if(this->uState == FORMSTATE_MAXIMIZED)
			{
				return;
			}
		}
		if(uHit == HIT_CAPTION || (uHit & HIT_RESIZE))
		{
			this->uFrameAction = uHit;
			this->iGrabX = pEvent->iScreenX;
			this->iGrabY = pEvent->iScreenY;
			this->rGrab = this->Bounds();
		}
		else if(uHit == HIT_MINIMIZE || uHit == HIT_MAXIMIZE || uHit == HIT_CLOSE)
		{
			this->uFrameAction = uHit;
			this->uPressedButton = uHit;
			this->SetHotButton(uHit);
			this->Invalidate(this->TitleButton(uHit));
		}
		return;
	}
	if(!this->pCapture)
	{
		this->SetHotButton((uHit == HIT_MINIMIZE || uHit == HIT_MAXIMIZE || uHit == HIT_CLOSE) ? uHit : HIT_NONE);
	}

	Control *pUnder = this->pMouseOwner ? this->pMouseOwner : (uHit == HIT_CLIENT) ? this->ChildAt(pMouse->iX, pMouse->iY) : NULL;

	//A press in the client area: that control gets the mouse until the buttons are released.
	if(uPressed && !this->pCapture && pUnder)
	{
		this->pCapture = pUnder;
		this->bCaptureLeft = (uPressed & MOUSEBUTTON_LEFT) != 0;
		this->bCaptureInside = true;
		this->iPressX = pMouse->iX;
		this->iPressY = pMouse->iY;
		pUnder->bItemPressed = false;
		if(this->bCaptureLeft && pUnder->CanFocus())
		{
			this->SetFocusTo(pUnder);
		}
		if(pUnder->Enabled())
		{
			this->SendMouse(pUnder, pMouse, MOUSE_DOWN);
		}
	}

	//Hover.
	if(!this->pCapture && this->pHover != pUnder)
	{
		Control *pOld = this->pHover;
		this->pHover = pUnder;
		if(pOld)
		{
			pOld->OnMouseLeave();
		}
		if(pUnder)
		{
			pUnder->OnMouseEnter();
		}
	}
	if(this->pCapture)
	{
		const bool bInside = Rect(this->pCapture->FormX(), this->pCapture->FormY(), this->pCapture->iWidth,
			this->pCapture->iHeight).Contains(pMouse->iX, pMouse->iY);
		if(bInside != this->bCaptureInside)
		{
			this->bCaptureInside = bInside;
			this->pCapture->Invalidate();
		}
	}

	//An item that is moved a few pixels with a button down starts to be dragged.
	const uint uCaptureButton = this->bCaptureLeft ? MOUSEBUTTON_LEFT : MOUSEBUTTON_RIGHT;
	if(this->pCapture && this->pCapture->bItemPressed && !this->pCapture->ItemDrag.IsEmpty() &&
		(pMouse->uButtons & uCaptureButton) && pMouse->uChanged == 0)
	{
		const int iDeltaX = pMouse->iX - this->iPressX;
		const int iDeltaY = pMouse->iY - this->iPressY;
		if(iDeltaX * iDeltaX + iDeltaY * iDeltaY >= DRAG_DISTANCE * DRAG_DISTANCE)
		{
			Control *pSource = this->pCapture;
			pSource->bItemPressed = false;
			this->uDragButton = uCaptureButton;
			pSource->ItemDrag.Raise(pSource);
			if(this->bDragging)
			{
				if(!this->bDraggingFiles)
				{
					this->DragTo(pMouse);
				}
				return;
			}
		}
	}

	Control *pTarget = this->pCapture ? this->pCapture : pUnder;
	if(pTarget && pTarget->Enabled() && pMouse->uChanged == 0 && pMouse->iWheel == 0)
	{
		this->SendMouse(pTarget, pMouse, MOUSE_MOVE);
	}
	if(pMouse->iWheel)
	{
		for(Control *pControl = pTarget; pControl; pControl = pControl->pParent)
		{
			if(pControl->Enabled() && this->SendMouse(pControl, pMouse, MOUSE_WHEEL))
			{
				break;
			}
		}
	}

	//A release: the click, or the context menu.
	if(uReleased && this->pCapture)
	{
		Control *pControl = this->pCapture;
		const bool bInside = this->bCaptureInside;
		const bool bLeft = this->bCaptureLeft;
		if(pMouse->uButtons == 0)
		{
			this->pCapture = NULL;
			this->bCaptureLeft = false;
		}
		if(!pControl->Enabled())
		{
			return;
		}
		this->SendMouse(pControl, pMouse, MOUSE_UP);
		pControl->Invalidate();
		if(bInside && bLeft && (uReleased & MOUSEBUTTON_LEFT))
		{
			const uint uNow = GetTickCount();
			//Two quick clicks at different places are not a double click, like on two items of a list.
			const int iDeltaX = this->iPressX - this->iLastClickX;
			const int iDeltaY = this->iPressY - this->iLastClickY;
			const bool bDouble = (this->pLastClick == pControl && uNow - this->uLastClick < Application::Prefs()->DoubleClickTime()
				&& iDeltaX * iDeltaX + iDeltaY * iDeltaY < DRAG_DISTANCE * DRAG_DISTANCE);
			this->pLastClick = bDouble ? NULL : pControl;
			this->uLastClick = uNow;
			this->iLastClickX = this->iPressX;
			this->iLastClickY = this->iPressY;
			pControl->PerformClick();
			if(bDouble && pControl->FindForm() == this) //The click may have removed it.
			{
				pControl->OnDoubleClick();
			}
		}
		else if(bInside && !bLeft && (uReleased & MOUSEBUTTON_RIGHT))
		{
			for(Control *pOwner = pControl; pOwner; pOwner = pOwner->pParent)
			{
				ContextMenu *pMenu = pOwner->ClickMenu();
				if(pMenu)
				{
					pMenu->Show(pOwner, pMouse->iX - pOwner->FormX(), pMouse->iY - pOwner->FormY());
					break;
				}
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Form::HandleKey(const KEYPRESS *pKey)
{
	const uint uModifiers = pKey->uModifiers;
	if(this->bDragging)
	{
		if(pKey->uKey == KEY_ESCAPE)
		{
			this->EndDrag(false);
		}
		return; //No keys while dragging.
	}
	if((uModifiers & KEYMOD_ALT) && pKey->uKey == KEY_F4)
	{
		if(this->bCanClose)
		{
			this->Close();
		}
		return;
	}
	if(this->pFocus && this->pFocus->Enabled() && this->pFocus->TakesKey(pKey) && this->pFocus->OnKeyDown(pKey))
	{
		return;
	}
	if(this->pMainMenu && this->pMainMenu->IsShown() && this->pMainMenu->HandleKey(pKey))
	{
		return; //Alt with a letter, F10, or the shortcut of a menu item.
	}
	if(this->pFocus && this->pFocus->Enabled() && this->pFocus->OnKeyDown(pKey))
	{
		return;
	}
	if(pKey->uKey == KEY_TAB && !(uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
	{
		this->MoveFocus(!(uModifiers & KEYMOD_SHIFT));
		return;
	}
	if(this->OnKeyDown(pKey))
	{
		return;
	}
	//Alt with a letter: the button with that letter after the "&" in its text.
	if((uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)) == KEYMOD_ALT)
	{
		const char cLetter = MenuKeyLetter(pKey->uKey);
		for(Control *pControl = this->NextInTree(this); cLetter && pControl && pControl != this; pControl = this->NextInTree(pControl))
		{
			if(pControl->IsShown() && pControl->Enabled() && pControl->OnMnemonic(cLetter))
			{
				return;
			}
		}
	}
	if(pKey->uKey == KEY_RETURN && this->pAccept)
	{
		this->pAccept->PerformClick();
	}
	else if(pKey->uKey == KEY_ESCAPE && this->pCancel)
	{
		this->pCancel->PerformClick();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Form::SetFocusTo(Control *pControl)
{
	if(pControl == this->pFocus)
	{
		return true;
	}
	Control *pOld = this->pFocus;
	this->pFocus = pControl;
	if(pOld)
	{
		pOld->OnLostFocus();
	}
	if(pControl)
	{
		pControl->OnGotFocus();
	}
	return true;
}

void Form::MoveFocus(bool bForward)
{
	Control *pNext = this->NextTabStop(this->pFocus, bForward);
	if(pNext)
	{
		this->SetFocusTo(pNext);
	}
}

Control *Form::NextInTree(Control *pControl)
{
	if(pControl->pFirstChild)
	{
		return pControl->pFirstChild;
	}
	for(; pControl && pControl != this; pControl = pControl->pParent)
	{
		if(pControl->pNext)
		{
			return pControl->pNext;
		}
	}
	return NULL;
}

Control *Form::NextTabStop(Control *pFrom, bool bForward)
{
	Control *pFirst = NULL;
	Control *pLast = NULL;
	Control *pBefore = NULL;
	Control *pAfter = NULL;
	bool bSeen = false;
	for(Control *pControl = this->NextInTree(this); pControl; pControl = this->NextInTree(pControl))
	{
		if(pControl == pFrom)
		{
			bSeen = true;
			continue;
		}
		if(!pControl->CanFocus())
		{
			continue;
		}
		pFirst = pFirst ? pFirst : pControl;
		pLast = pControl;
		if(!bSeen)
		{
			pBefore = pControl;
		}
		else if(!pAfter)
		{
			pAfter = pControl;
		}
	}
	if(bForward)
	{
		return pAfter ? pAfter : pFirst;
	}
	return (bSeen && pBefore) ? pBefore : pLast;
}

void Form::Forget(Control *pControl)
{
	if(this->pFocus && pControl->Contains(this->pFocus))
	{
		this->pFocus = NULL;
	}
	if(this->pHover && pControl->Contains(this->pHover))
	{
		this->pHover = NULL;
	}
	if(this->pMouseOwner && pControl->Contains(this->pMouseOwner))
	{
		this->pMouseOwner = NULL;
	}
	if(this->pCapture && pControl->Contains(this->pCapture))
	{
		this->pCapture = NULL;
	}
	if((this->pDragSource && pControl->Contains(this->pDragSource)) ||
		(this->pDragTarget && pControl->Contains(this->pDragTarget)))
	{
		this->bDragging = false;
		this->pDragSource = NULL;
		this->pDragTarget = NULL;
	}
	if(this->pAccept && pControl->Contains(this->pAccept))
	{
		this->pAccept = NULL;
	}
	if(this->pCancel && pControl->Contains(this->pCancel))
	{
		this->pCancel = NULL;
	}
	if(this->pLastClick && pControl->Contains(this->pLastClick))
	{
		this->pLastClick = NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
