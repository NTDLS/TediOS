////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_GAMEVIEW_CPP_
#define _GAME_GAMEVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of GameView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "GameView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

GameView::GameView(void)
{
	this->pPixels = NULL;
	this->iViewWidth = 0;
	this->iViewHeight = 0;
	this->bFixedSize = false;
	this->iFrameRate = 60;
	this->uLastFrame = 0;
	this->uNextFrame = 0;
	this->uSecondStart = 0;
	this->iFrames = 0;
	this->iFramesPerSecond = 0;
	memset(&this->Keys, 0, sizeof(this->Keys));
	memset(&this->Motion, 0, sizeof(this->Motion));
	this->bHasKeyboard = false;
	this->bCaptured = false;
	this->SetTabStop(true);
	this->Clock.Tick.Add(this, &GameView::OnTick);
}

GameView::~GameView(void)
{
	this->ReleaseMouse();
	delete [] this->pPixels;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes the memory for a picture of this size. The picture is black until the next OnRender().
void GameView::SetViewSize(int iWidth, int iHeight)
{
	if(iWidth == this->iViewWidth && iHeight == this->iViewHeight)
	{
		return;
	}
	delete [] this->pPixels;
	this->pPixels = NULL;
	this->iViewWidth = 0;
	this->iViewHeight = 0;
	if(iWidth > 0 && iHeight > 0)
	{
		this->pPixels = new uint[iWidth * iHeight];
		memset(this->pPixels, 0, iWidth * iHeight * sizeof(uint));
		this->iViewWidth = iWidth;
		this->iViewHeight = iHeight;
	}
}

//Keeps the picture at this size, whatever the size of the control is. OnPaint() stretches it.
void GameView::SetResolution(int iWidth, int iHeight)
{
	this->bFixedSize = iWidth > 0 && iHeight > 0;
	this->SetViewSize(this->bFixedSize ? iWidth : this->iWidth, this->bFixedSize ? iHeight : this->iHeight);
	this->Invalidate();
}

//Without SetResolution(), the picture always has the size of the control.
void GameView::OnResize(void)
{
	if(!this->bFixedSize)
	{
		this->SetViewSize(this->iWidth, this->iHeight);
		this->RenderNow(); //Else it would be black until the next frame.
	}
	Control::OnResize();
}

void GameView::SetFrameRate(int iFrames)
{
	this->iFrameRate = iFrames;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GameView::Start(void)
{
	if(!this->Clock.Enabled())
	{
		this->uLastFrame = GetTickCount();
		this->uNextFrame = this->uLastFrame;
		this->uSecondStart = this->uLastFrame;
		this->iFrames = 0;
		this->Clock.SetInterval(1);
		this->Clock.Start();
	}
}

void GameView::Stop(void)
{
	this->Clock.Stop();
	this->ReleaseMouse();
}

//One frame: measures the time, reads the keys and the mouse, and lets the game move and draw. Then sets the timer for the next one.
void GameView::OnTick(Component *pSender)
{
	const uint uNow = GetTickCount();
	float fSeconds = (float)(int)(uNow - this->uLastFrame) / 1000.0f;
	fSeconds = (fSeconds > GAMEVIEW_MAX_STEP) ? GAMEVIEW_MAX_STEP : fSeconds;
	this->uLastFrame = uNow;

	this->iFrames++;
	if(uNow - this->uSecondStart >= 1000)
	{
		this->iFramesPerSecond = this->iFrames * 1000 / (int)(uNow - this->uSecondStart);
		this->iFrames = 0;
		this->uSecondStart = uNow;
	}

	this->bHasKeyboard = Keyboard::GetState(&this->Keys);
	memset(&this->Motion, 0, sizeof(this->Motion));
	if(this->bCaptured)
	{
		this->bCaptured = Mouse::GetMotion(&this->Motion);
		if(!this->bCaptured)
		{
			this->SetMouseOwner(false); //Another window became active.
		}
	}

	this->OnUpdate(fSeconds);
	this->RenderNow();
	if(!this->Clock.Enabled())
	{
		return; //It stopped itself.
	}

	if(this->iFrameRate <= 0)
	{
		this->Clock.SetInterval(0); //No limit: the next frame as soon as the events are handled and the window is painted, not after a wait for the timer.
		return;
	}

	//The frames are at fixed times, however long this one took. The time that is lost when they are too slow is not made up.
	const uint uLength = (this->iFrameRate > 0) ? (uint)(1000 / this->iFrameRate) : 1;
	this->uNextFrame += uLength;
	const uint uDone = GetTickCount();
	const int iLeft = (int)(this->uNextFrame - uDone);
	if(iLeft < 1 || iLeft > (int)uLength)
	{
		this->uNextFrame = uDone; //Too slow: no waiting, only what the system can do.
	}
	this->Clock.SetInterval(this->uNextFrame - uDone);
}

//Lets the game draw the picture, without moving anything. Like for a game that is paused, or one that only changes on a click.
void GameView::RenderNow(void)
{
	if(this->pPixels)
	{
		Painter Paint(this->pPixels, this->iViewWidth, this->iViewHeight);
		this->OnRender(&Paint);
		this->Invalidate();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//False if there is no mouse, or another window is active. Esc should always call ReleaseMouse(), else there is no way to
//	get the pointer back.
//The clicks have to come here too, although the hidden pointer can be anywhere.
void GameView::SetMouseOwner(bool bOwner)
{
	Form *pForm = this->FindForm();
	if(pForm)
	{
		pForm->SetMouseOwner(bOwner ? this : NULL);
	}
}

bool GameView::CaptureMouse(void)
{
	if(!this->bCaptured)
	{
		this->bCaptured = Mouse::Capture();
		this->SetMouseOwner(this->bCaptured);
	}
	return this->bCaptured;
}

void GameView::ReleaseMouse(void)
{
	if(this->bCaptured)
	{
		this->bCaptured = false;
		this->SetMouseOwner(false);
		Mouse::Release();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The part of the control that the picture is stretched to: as large as it fits without changing its shape, in the middle.
//	OnPaint() makes the rest of the control black.
Rect GameView::Target(void)
{
	if(!this->bFixedSize || this->iViewWidth <= 0 || this->iViewHeight <= 0)
	{
		return Rect(0, 0, this->iWidth, this->iHeight);
	}
	int iShownWidth = this->iWidth;
	int iShownHeight = this->iWidth * this->iViewHeight / this->iViewWidth;
	if(iShownHeight > this->iHeight)
	{
		iShownHeight = this->iHeight;
		iShownWidth = this->iHeight * this->iViewWidth / this->iViewHeight;
	}
	return Rect((this->iWidth - iShownWidth) / 2, (this->iHeight - iShownHeight) / 2, iShownWidth, iShownHeight);
}

//The opposite of what OnPaint() does: which pixel of the picture is at this place in the control. It can be outside of the
//	picture, when the mouse is on a black bar.
int GameView::ToViewX(int iX)
{
	const Rect rTarget = this->Target();
	return rTarget.iWidth ? (iX - rTarget.iX) * this->iViewWidth / rTarget.iWidth : 0;
}

int GameView::ToViewY(int iY)
{
	const Rect rTarget = this->Target();
	return rTarget.iHeight ? (iY - rTarget.iY) * this->iViewHeight / rTarget.iHeight : 0;
}

//Copies the picture that OnRender() drew to the window. This does not call the game.
void GameView::OnPaint(Painter *pPainter)
{
	const Rect rTarget = this->Target();
	if(rTarget.iWidth != this->iWidth || rTarget.iHeight != this->iHeight)
	{
		pPainter->FillRect(0, 0, this->iWidth, rTarget.iY, RGB(0, 0, 0));
		pPainter->FillRect(0, rTarget.Bottom(), this->iWidth, this->iHeight - rTarget.Bottom(), RGB(0, 0, 0));
		pPainter->FillRect(0, 0, rTarget.iX, this->iHeight, RGB(0, 0, 0));
		pPainter->FillRect(rTarget.Right(), 0, this->iWidth - rTarget.Right(), this->iHeight, RGB(0, 0, 0));
	}
	pPainter->DrawPixels(rTarget, this->pPixels, this->iViewWidth, this->iViewHeight);
}

void GameView::DrawMessage(Painter *pPainter, const char *sTitle, const char *sText)
{
	const int iScale = 4;
	const Rect rBox(0, this->iViewHeight / 2 - 80, this->iViewWidth, 130);
	pPainter->BlendRect(rBox, RGB(0, 0, 0), 150);
	const int iX = (this->iViewWidth - Painter::TextWidth(sTitle, iScale)) / 2;
	pPainter->DrawTextScaled(iX + 3, rBox.iY + 17, sTitle, RGB(0, 0, 0), iScale);
	pPainter->DrawTextScaled(iX, rBox.iY + 14, sTitle, RGB(255, 255, 255), iScale);
	pPainter->DrawTextAligned(Rect(0, rBox.iY + 92, this->iViewWidth, Painter::LineHeight()), sText, RGB(220, 230, 210), TEXTALIGN_CENTER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
