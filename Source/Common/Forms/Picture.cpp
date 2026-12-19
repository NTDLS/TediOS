///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PICTURE_CPP_
#define _FORMS_PICTURE_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Picture.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Picture.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Picture::Picture(void)
{
	this->pImage = NULL;
	this->uLoadError = IMAGE_OK;
	this->uSizeMode = PICTURE_NORMAL;
	this->bBorder = false;
	this->iWidth = 100;
	this->iHeight = 100;
}

bool Picture::Load(const char *sPath)
{
	this->pImage = NULL;
	const bool bLoaded = this->Loaded.Load(sPath);
	this->uLoadError = this->Loaded.Error();
	if(bLoaded)
	{
		this->pImage = &this->Loaded;
	}
	this->Changed();
	return bLoaded;
}

void Picture::SetImage(Image *pImage)
{
	this->pImage = pImage;
	this->Loaded.Clear();
	this->Changed();
}

void Picture::SetSizeMode(uint uMode)
{
	this->uSizeMode = uMode;
	this->Changed();
}

void Picture::SetBorder(bool bBorder)
{
	this->bBorder = bBorder;
	this->Changed();
}

void Picture::Changed(void)
{
	if(this->uSizeMode == PICTURE_AUTOSIZE && this->pImage && !this->pImage->IsEmpty())
	{
		const int iBorder = this->bBorder ? 2 : 0;
		this->SetSize(this->pImage->Width() + iBorder, this->pImage->Height() + iBorder);
	}
	this->Invalidate();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Rect Picture::ImageRect(void)
{
	if(!this->pImage || this->pImage->IsEmpty())
	{
		return Rect();
	}
	const int iBorder = this->bBorder ? 1 : 0;
	const Rect rInside(iBorder, iBorder, this->iWidth - (iBorder * 2), this->iHeight - (iBorder * 2));
	const int iWidth = this->pImage->Width();
	const int iHeight = this->pImage->Height();
	switch(this->uSizeMode)
	{
		case PICTURE_CENTER:
			return Rect(rInside.iX + (rInside.iWidth - iWidth) / 2, rInside.iY + (rInside.iHeight - iHeight) / 2,
				iWidth, iHeight);
		case PICTURE_STRETCH:
			return rInside;
		case PICTURE_ZOOM:
		{
			if(rInside.IsEmpty())
			{
				return Rect();
			}
			//As wide as the inside, unless that makes it too high: then as high. Both sides are at most
			//IMAGE_MAX_SIZE, and so is a screen, so the products fit.
			int iZoomWidth = rInside.iWidth;
			int iZoomHeight = (iHeight * rInside.iWidth) / iWidth;
			if(iZoomHeight > rInside.iHeight)
			{
				iZoomHeight = rInside.iHeight;
				iZoomWidth = (iWidth * rInside.iHeight) / iHeight;
			}
			iZoomWidth = (iZoomWidth > 0) ? iZoomWidth : 1;
			iZoomHeight = (iZoomHeight > 0) ? iZoomHeight : 1;
			return Rect(rInside.iX + (rInside.iWidth - iZoomWidth) / 2, rInside.iY + (rInside.iHeight - iZoomHeight) / 2,
				iZoomWidth, iZoomHeight);
		}
	}
	return Rect(rInside.iX, rInside.iY, iWidth, iHeight);	//PICTURE_NORMAL and PICTURE_AUTOSIZE.
}

void Picture::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const Rect rImage = this->ImageRect();
	if(!rImage.IsEmpty())
	{
		//Kept inside the border, which is drawn last: a picture larger than the control is cut off by the clip.
		pPainter->DrawImage(rImage, this->pImage, this->Enabled() ? 255 : 128);
	}
	if(this->bBorder)
	{
		pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
