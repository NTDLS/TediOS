////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_IMAGEBOX_CPP_
#define _FORMS_IMAGEBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ImageBox.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ImageBox.h"
#include "Application.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SQUARE_SIZE		8		//Of the pattern behind a transparent picture.
#define SCROLL_STEP		16

#define COLOR_SQUARE	RGB(255, 255, 255)
#define COLOR_SQUARE_2	RGB(204, 204, 204)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ImageBox::ImageBox(void)
	: Horizontal(false), Vertical(true)
{
	this->pImage = NULL;
	this->iZoom = IMAGEBOX_ACTUAL;
	this->bFit = false;
	this->bPanning = false;
	this->iPanX = 0;
	this->iPanY = 0;
	this->SetTabStop(true);
	this->SetBackColor(COLOR_THUMB);

	this->Horizontal.SetVisible(false);
	this->Horizontal.SetSmallChange(SCROLL_STEP);
	this->Horizontal.Scroll.Add(this, &ImageBox::OnScroll);
	this->Add(&this->Horizontal);
	this->Vertical.SetVisible(false);
	this->Vertical.SetSmallChange(SCROLL_STEP);
	this->Vertical.Scroll.Add(this, &ImageBox::OnScroll);
	this->Add(&this->Vertical);
}

void ImageBox::SetImage(Image *pImage)
{
	this->pImage = pImage;
	this->ImageChanged();
}

void ImageBox::ImageChanged(void)
{
	this->Layout();
	this->ZoomChanged.Raise(this);
}

void ImageBox::SetFit(void)
{
	this->bFit = true;
	this->ImageChanged();
}

void ImageBox::SetZoom(int iZoom)
{
	const Rect rView = this->View();
	this->ZoomAt(iZoom, rView.iWidth / 2, rView.iHeight / 2);
}

void ImageBox::ZoomIn(void)
{
	const Rect rView = this->View();
	this->ZoomStep(true, rView.iWidth / 2, rView.iHeight / 2);
}

void ImageBox::ZoomOut(void)
{
	const Rect rView = this->View();
	this->ZoomStep(false, rView.iWidth / 2, rView.iHeight / 2);
}

int ImageBox::Percent(void)
{
	if(this->bFit && this->pImage && !this->pImage->IsEmpty())
	{
		const int iPercent = (this->ImageRect().iWidth * 100 + this->pImage->Width() / 2) / this->pImage->Width();
		return (iPercent > 0) ? iPercent : 1;
	}
	return this->iZoom * 100 / 8;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int ImageBox::Scaled(int iPixels, int iZoom)
{
	const int iScaled = iPixels * iZoom / 8;
	return (iScaled > 0) ? iScaled : 1;
}

Rect ImageBox::View(void)
{
	const int iWidth = this->iWidth - (this->Vertical.Visible() ? SCROLLBAR_SIZE : 0);
	const int iHeight = this->iHeight - (this->Horizontal.Visible() ? SCROLLBAR_SIZE : 0);
	return Rect(0, 0, (iWidth > 0) ? iWidth : 0, (iHeight > 0) ? iHeight : 0);
}

void ImageBox::Layout(void)
{
	bool bHorizontal = false;
	bool bVertical = false;
	int iImageWidth = 0;
	int iImageHeight = 0;
	if(!this->bFit && this->pImage && !this->pImage->IsEmpty())
	{
		iImageWidth = this->Scaled(this->pImage->Width(), this->iZoom);
		iImageHeight = this->Scaled(this->pImage->Height(), this->iZoom);
		//A bar takes room, which can make the other one necessary.
		bHorizontal = iImageWidth > this->iWidth;
		bVertical = iImageHeight > this->iHeight - (bHorizontal ? SCROLLBAR_SIZE : 0);
		bHorizontal = iImageWidth > this->iWidth - (bVertical ? SCROLLBAR_SIZE : 0);
	}
	this->Horizontal.SetVisible(bHorizontal);
	this->Vertical.SetVisible(bVertical);
	const Rect rView = this->View();
	this->Horizontal.SetBounds(0, rView.iHeight, rView.iWidth, SCROLLBAR_SIZE);
	this->Horizontal.SetRange(iImageWidth, rView.iWidth);
	this->Vertical.SetBounds(rView.iWidth, 0, SCROLLBAR_SIZE, rView.iHeight);
	this->Vertical.SetRange(iImageHeight, rView.iHeight);
	this->Invalidate();
}

//In the middle when it is smaller than the view.
Rect ImageBox::ImageRect(void)
{
	if(!this->pImage || this->pImage->IsEmpty())
	{
		return Rect();
	}
	const Rect rView = this->View();
	const int iImageWidth = this->pImage->Width();
	const int iImageHeight = this->pImage->Height();
	int iWidth = iImageWidth;
	int iHeight = iImageHeight;
	if(!this->bFit)
	{
		iWidth = this->Scaled(iImageWidth, this->iZoom);
		iHeight = this->Scaled(iImageHeight, this->iZoom);
	}
	else if(iWidth > rView.iWidth || iHeight > rView.iHeight)
	{
		//As wide as the view, unless that makes it too high. Both sides are at most IMAGE_MAX_SIZE, so the products fit.
		iWidth = rView.iWidth;
		iHeight = iImageHeight * rView.iWidth / iImageWidth;
		if(iHeight > rView.iHeight)
		{
			iHeight = rView.iHeight;
			iWidth = iImageWidth * rView.iHeight / iImageHeight;
		}
		iWidth = (iWidth > 0) ? iWidth : 1;
		iHeight = (iHeight > 0) ? iHeight : 1;
	}
	return Rect((iWidth < rView.iWidth) ? (rView.iWidth - iWidth) / 2 : -this->Horizontal.Value(),
		(iHeight < rView.iHeight) ? (rView.iHeight - iHeight) / 2 : -this->Vertical.Value(), iWidth, iHeight);
}

//Rounds down, also below 0: the pixel left of the image is -1 and not 0.
static int PixelOf(int iOffset, int iPixels, int iScaled)
{
	//The product can be larger than an int. A double holds it exactly.
	const double dPixel = (double)iOffset * iPixels / iScaled;
	const int iPixel = (int)dPixel;
	return ((double)iPixel > dPixel) ? iPixel - 1 : iPixel;
}

bool ImageBox::PixelAt(int iX, int iY, int *pX, int *pY)
{
	const Rect rImage = this->ImageRect();
	if(rImage.IsEmpty())
	{
		*pX = *pY = -1;
		return false;
	}
	*pX = PixelOf(iX - rImage.iX, this->pImage->Width(), rImage.iWidth);
	*pY = PixelOf(iY - rImage.iY, this->pImage->Height(), rImage.iHeight);
	return rImage.Contains(iX, iY) && this->View().Contains(iX, iY);
}

void ImageBox::InvalidateImage(const Rect &rPixels)
{
	const Rect rImage = this->ImageRect();
	if(rImage.IsEmpty() || rPixels.IsEmpty())
	{
		return;
	}
	//One more on each side, for what was rounded.
	const int iImageWidth = this->pImage->Width();
	const int iImageHeight = this->pImage->Height();
	const int iLeft = rImage.iX + PixelOf(rPixels.iX, rImage.iWidth, iImageWidth) - 1;
	const int iTop = rImage.iY + PixelOf(rPixels.iY, rImage.iHeight, iImageHeight) - 1;
	const int iRight = rImage.iX + PixelOf(rPixels.Right(), rImage.iWidth, iImageWidth) + 2;
	const int iBottom = rImage.iY + PixelOf(rPixels.Bottom(), rImage.iHeight, iImageHeight) + 2;
	const Rect rArea = Rect(iLeft, iTop, iRight - iLeft, iBottom - iTop).Intersect(this->View());
	if(!rArea.IsEmpty())
	{
		this->Invalidate(rArea);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ImageBox::ZoomAt(int iZoom, int iX, int iY)
{
	if(iZoom < IMAGEBOX_MIN_ZOOM || iZoom > IMAGEBOX_MAX_ZOOM || (iZoom == this->iZoom && !this->bFit))
	{
		return;
	}
	const Rect rBefore = this->ImageRect();
	this->iZoom = iZoom;
	this->bFit = false;
	this->Layout();
	if(!rBefore.IsEmpty())
	{
		const Rect rAfter = this->ImageRect();
		this->Horizontal.SetValue(PixelOf(iX - rBefore.iX, rAfter.iWidth, rBefore.iWidth) - iX);
		this->Vertical.SetValue(PixelOf(iY - rBefore.iY, rAfter.iHeight, rBefore.iHeight) - iY);
	}
	this->ZoomChanged.Raise(this);
}

void ImageBox::ZoomStep(bool bIn, int iX, int iY)
{
	int iNext = this->iZoom;
	if(!this->bFit)
	{
		iNext = bIn ? iNext * 2 : iNext / 2;
	}
	else{
		//From what it fits at to the next step.
		const int iPercent = this->Percent();
		iNext = bIn ? IMAGEBOX_MIN_ZOOM : IMAGEBOX_MAX_ZOOM;
		while(bIn && iNext < IMAGEBOX_MAX_ZOOM && iNext * 100 / 8 <= iPercent)
		{
			iNext *= 2;
		}
		while(!bIn && iNext > IMAGEBOX_MIN_ZOOM && iNext * 100 / 8 >= iPercent)
		{
			iNext /= 2;
		}
	}
	this->ZoomAt(iNext, iX, iY);
}

void ImageBox::ScrollBy(int iX, int iY)
{
	this->Horizontal.SetValue(this->Horizontal.Value() + iX);
	this->Vertical.SetValue(this->Vertical.Value() + iY);
	this->Invalidate();
}

void ImageBox::OnScroll(Component *pSender)
{
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ImageBox::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->BackColor());
	const Rect rImage = this->ImageRect();
	if(!rImage.IsEmpty())
	{
		const Rect rSeen = rImage.Intersect(pPainter->Clip()).Intersect(this->View());
		for(int iY = rSeen.iY - rSeen.iY % SQUARE_SIZE; iY < rSeen.Bottom(); iY += SQUARE_SIZE)
		{
			for(int iX = rSeen.iX - rSeen.iX % SQUARE_SIZE; iX < rSeen.Right(); iX += SQUARE_SIZE)
			{
				pPainter->FillRect(Rect(iX, iY, SQUARE_SIZE, SQUARE_SIZE).Intersect(rSeen),
					((iX + iY) / SQUARE_SIZE % 2) ? COLOR_SQUARE_2 : COLOR_SQUARE);
			}
		}
		pPainter->DrawImage(rImage, this->pImage);
	}
	if(this->Horizontal.Visible() && this->Vertical.Visible())
	{
		const Rect rView = this->View();
		pPainter->FillRect(rView.iWidth, rView.iHeight, SCROLLBAR_SIZE, SCROLLBAR_SIZE, COLOR_FACE);
	}
}

void ImageBox::OnResize(void)
{
	Control::OnResize();
	this->Layout();
	if(this->bFit)
	{
		this->ZoomChanged.Raise(this);
	}
}

void ImageBox::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Focus();
	this->iPanX = pMouse->iX;
	this->iPanY = pMouse->iY;
}

void ImageBox::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(this->bPanning && (pMouse->uButtons & MOUSEBUTTON_LEFT))
	{
		this->ScrollBy(this->iPanX - pMouse->iX, this->iPanY - pMouse->iY);
		this->iPanX = pMouse->iX;
		this->iPanY = pMouse->iY;
	}
}

bool ImageBox::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(this->bPanning || (pMouse->uModifiers & KEYMOD_CTRL))
	{
		if(!this->pImage || this->pImage->IsEmpty())
		{
			return true;
		}
		this->ZoomStep(pMouse->iWheel < 0, pMouse->iX, pMouse->iY);
	}
	else if(pMouse->uModifiers & KEYMOD_SHIFT)
	{
		this->ScrollBy(pMouse->iWheel * Application::Prefs()->WheelLines() * SCROLL_STEP, 0);
	}
	else{
		this->ScrollBy(0, pMouse->iWheel * Application::Prefs()->WheelLines() * SCROLL_STEP);
	}
	return true;
}

bool ImageBox::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
	{
		return false;
	}
	const int iPage = this->View().iHeight - SCROLL_STEP;
	switch(pKey->uKey)
	{
		case KEY_ARROWLEFT:		this->ScrollBy(-SCROLL_STEP, 0);	return true;
		case KEY_ARROWRIGHT:	this->ScrollBy(SCROLL_STEP, 0);		return true;
		case KEY_ARROWUP:		this->ScrollBy(0, -SCROLL_STEP);	return true;
		case KEY_ARROWDOWN:		this->ScrollBy(0, SCROLL_STEP);		return true;
		case KEY_PAGEUP:		this->ScrollBy(0, -iPage);			return true;
		case KEY_PAGEDOWN:		this->ScrollBy(0, iPage);			return true;
	}
	switch(pKey->cCharacter)
	{
		case '+':
		case '=':	this->ZoomIn();						return true;
		case '-':	this->ZoomOut();					return true;
		case '1':	this->SetZoom(IMAGEBOX_ACTUAL);		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
