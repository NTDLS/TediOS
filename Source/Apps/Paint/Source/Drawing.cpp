////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAINT_DRAWING_CPP_
#define _PAINT_DRAWING_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Drawing.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"
#include "Drawing.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *sNoMemory = "There is not enough memory for the picture.";

static uint PixelBytes(int iWidth, int iHeight)
{
	return (uint)iWidth * (uint)iHeight * sizeof(uint);
}

//A part of one picture to the same place of another, or to and from pixels that are only that part.
static void CopyPixels(uint *pTo, int iToWidth, const uint *pFrom, int iFromWidth, int iWidth, int iHeight)
{
	for(int iRow = 0; iRow < iHeight; iRow++)
	{
		memcpy(pTo + iRow * iToWidth, pFrom + iRow * iFromWidth, iWidth * sizeof(uint));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Drawing::Drawing(void)
{
	this->pPicture = new Image();
	this->pBefore = NULL;
	this->bBegun = false;
	this->sError = "";
	this->iCount = 0;
	this->iPosition = 0;
	this->iSaved = 0;
}

Drawing::~Drawing(void)
{
	this->FreeSteps(0);
	free(this->pBefore);
	delete this->pPicture;
}

bool Drawing::Start(Image *pNew)
{
	uint *pCopy = (uint *)malloc(PixelBytes(pNew->Width(), pNew->Height()));
	if(!pCopy)
	{
		this->sError = sNoMemory;
		delete pNew;
		return false;
	}
	memcpy(pCopy, pNew->Pixels(), PixelBytes(pNew->Width(), pNew->Height()));
	free(this->pBefore);
	this->pBefore = pCopy;
	delete this->pPicture;
	this->pPicture = pNew;
	this->bBegun = false;
	this->FreeSteps(0);
	this->iPosition = 0;
	this->iSaved = 0;
	this->rStep = Rect();
	this->rChanged = Rect(0, 0, pNew->Width(), pNew->Height());
	return true;
}

bool Drawing::New(int iWidth, int iHeight, uint uColor)
{
	Image *pNew = new Image();
	if(!pNew->Create(iWidth, iHeight, uColor))
	{
		this->sError = pNew->ErrorText();
		delete pNew;
		return false;
	}
	return this->Start(pNew);
}

bool Drawing::Load(const char *sPath)
{
	Image *pNew = new Image();
	if(!pNew->Load(sPath))
	{
		this->sError = pNew->ErrorText();
		delete pNew;
		return false;
	}
	return this->Start(pNew);
}

bool Drawing::HasTransparency(void)
{
	const uint uCount = (uint)this->pPicture->Width() * (uint)this->pPicture->Height();
	for(uint uPixel = 0; uPixel < uCount; uPixel++)
	{
		if(ARGB_ALPHA(this->pPicture->Pixels()[uPixel]) != 255)
		{
			return true;
		}
	}
	return false;
}

Rect Drawing::Changed(void)
{
	const Rect rResult = this->rChanged;
	this->rChanged = Rect();
	return rResult;
}

void Drawing::Touch(const Rect &rArea)
{
	const Rect rInside = rArea.Intersect(Rect(0, 0, this->pPicture->Width(), this->pPicture->Height()));
	if(!rInside.IsEmpty())
	{
		this->rStep = this->rStep.Union(rInside);
		this->rChanged = this->rChanged.Union(rInside);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A step:

bool Drawing::Begin(void)
{
	if(this->bBegun || this->pPicture->IsEmpty())
	{
		return false;
	}
	this->bBegun = true;
	this->rStep = Rect();
	return true;
}

void Drawing::Restore(void)
{
	if(!this->rStep.IsEmpty())
	{
		const int iWidth = this->pPicture->Width();
		const int iFirst = this->rStep.iY * iWidth + this->rStep.iX;
		CopyPixels(this->pPicture->Pixels() + iFirst, iWidth, this->pBefore + iFirst, iWidth, this->rStep.iWidth, this->rStep.iHeight);
		this->rChanged = this->rChanged.Union(this->rStep);
		this->rStep = Rect();
	}
}

void Drawing::Cancel(void)
{
	if(this->bBegun)
	{
		this->Restore();
		this->bBegun = false;
	}
}

void Drawing::End(void)
{
	if(!this->bBegun)
	{
		return;
	}
	this->bBegun = false;
	if(this->rStep.IsEmpty())
	{
		return;
	}
	const int iWidth = this->pPicture->Width();
	const int iFirst = this->rStep.iY * iWidth + this->rStep.iX;
	uint *pPixels = (uint *)malloc(PixelBytes(this->rStep.iWidth, this->rStep.iHeight));
	if(pPixels)
	{
		CopyPixels(pPixels, this->rStep.iWidth, this->pBefore + iFirst, iWidth, this->rStep.iWidth, this->rStep.iHeight);
	}
	this->AddStep(this->rStep, pPixels, iWidth, this->pPicture->Height());
	CopyPixels(this->pBefore + iFirst, iWidth, this->pPicture->Pixels() + iFirst, iWidth, this->rStep.iWidth, this->rStep.iHeight);
	this->rStep = Rect();
}

uint Drawing::StepSize(const STEP *pStep)
{
	return PixelBytes(pStep->rArea.iWidth, pStep->rArea.iHeight);
}

void Drawing::FreeSteps(int iFrom)
{
	for(int iStep = iFrom; iStep < this->iCount; iStep++)
	{
		free(this->Steps[iStep].pPixels);
	}
	this->iCount = (iFrom < this->iCount) ? iFrom : this->iCount;
}

//Owns pPixels from now on. NULL: there was no memory for it, then nothing before this can be undone either.
bool Drawing::AddStep(const Rect &rArea, const uint *pPixels, int iWidth, int iHeight)
{
	//What was undone is gone now.
	this->FreeSteps(this->iPosition);
	if(this->iSaved > this->iPosition)
	{
		this->iSaved = -1;
	}
	if(!pPixels)
	{
		this->FreeSteps(0);
		this->iPosition = 0;
		this->iSaved = -1;
		return false;
	}

	//The oldest ones go when there are too many, or they take too much memory.
	uint uTotal = PixelBytes(rArea.iWidth, rArea.iHeight);
	int iDrop = this->iCount;
	while(iDrop > 0 && this->iCount - iDrop < DRAWING_MAX_STEPS - 1 && uTotal + StepSize(&this->Steps[iDrop - 1]) <= DRAWING_UNDO_SIZE)
	{
		uTotal += StepSize(&this->Steps[--iDrop]);
	}
	for(int iStep = 0; iStep < this->iCount; iStep++)
	{
		if(iStep < iDrop)
		{
			free(this->Steps[iStep].pPixels);
		}
		else{
			this->Steps[iStep - iDrop] = this->Steps[iStep];
		}
	}
	this->iCount -= iDrop;
	this->iSaved = (this->iSaved >= iDrop) ? this->iSaved - iDrop : -1;

	STEP *pStep = &this->Steps[this->iCount++];
	pStep->rArea = rArea;
	pStep->pPixels = (uint *)pPixels;
	pStep->iWidth = iWidth;
	pStep->iHeight = iHeight;
	this->iPosition = this->iCount;
	return true;
}

void Drawing::Swap(STEP *pStep)
{
	const int iWidth = this->pPicture->Width();
	const int iHeight = this->pPicture->Height();
	if(pStep->iWidth == iWidth && pStep->iHeight == iHeight)
	{
		//Row by row: the pixels of the step go to the picture, and the ones of the picture, which pBefore has too, to the step.
		const Rect rArea = pStep->rArea;
		for(int iRow = 0; iRow < rArea.iHeight; iRow++)
		{
			uint *pKept = pStep->pPixels + iRow * rArea.iWidth;
			const int iFirst = (rArea.iY + iRow) * iWidth + rArea.iX;
			memcpy(this->pPicture->Pixels() + iFirst, pKept, rArea.iWidth * sizeof(uint));
			memcpy(pKept, this->pBefore + iFirst, rArea.iWidth * sizeof(uint));
			memcpy(this->pBefore + iFirst, this->pPicture->Pixels() + iFirst, rArea.iWidth * sizeof(uint));
		}
		this->rChanged = this->rChanged.Union(rArea);
		return;
	}

	//Another size: pBefore is the picture of now, so it becomes the step, and the pixels of the step the new pBefore.
	Image *pNew = new Image();
	if(!pNew->Create(pStep->iWidth, pStep->iHeight))
	{
		delete pNew; //The picture stays as it is, and can not go back any further.
		this->FreeSteps(0);
		this->iPosition = 0;
		this->iSaved = -1;
		return;
	}
	memcpy(pNew->Pixels(), pStep->pPixels, PixelBytes(pStep->iWidth, pStep->iHeight));
	uint *pKept = pStep->pPixels;
	pStep->pPixels = this->pBefore;
	this->pBefore = pKept;
	pStep->rArea = Rect(0, 0, iWidth, iHeight);
	pStep->iWidth = iWidth;
	pStep->iHeight = iHeight;
	delete this->pPicture;
	this->pPicture = pNew;
	this->rChanged = Rect(0, 0, pNew->Width(), pNew->Height());
}

void Drawing::Undo(void)
{
	if(this->CanUndo())
	{
		this->iPosition--;
		this->Swap(&this->Steps[this->iPosition]);
	}
}

void Drawing::Redo(void)
{
	if(this->CanRedo())
	{
		this->iPosition++;
		this->Swap(&this->Steps[this->iPosition - 1]);
	}
}

bool Drawing::Resize(int iWidth, int iHeight, uint uColor)
{
	const int iOldWidth = this->pPicture->Width();
	const int iOldHeight = this->pPicture->Height();
	if(this->bBegun || (iWidth == iOldWidth && iHeight == iOldHeight))
	{
		return true;
	}
	Image *pNew = new Image();
	if(!pNew->Create(iWidth, iHeight, uColor))
	{
		this->sError = pNew->ErrorText();
		delete pNew;
		return false;
	}
	uint *pCopy = (uint *)malloc(PixelBytes(iWidth, iHeight));
	if(!pCopy)
	{
		this->sError = sNoMemory;
		delete pNew;
		return false;
	}
	CopyPixels(pNew->Pixels(), iWidth, this->pPicture->Pixels(), iOldWidth, (iWidth < iOldWidth) ? iWidth : iOldWidth,
		(iHeight < iOldHeight) ? iHeight : iOldHeight);
	memcpy(pCopy, pNew->Pixels(), PixelBytes(iWidth, iHeight));
	this->AddStep(Rect(0, 0, iOldWidth, iOldHeight), this->pBefore, iOldWidth, iOldHeight);
	this->pBefore = pCopy;
	delete this->pPicture;
	this->pPicture = pNew;
	this->rChanged = Rect(0, 0, iWidth, iHeight);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing:

void Drawing::Span(int iY, int iLeft, int iRight, uint uColor)
{
	const int iWidth = this->pPicture->Width();
	iLeft = (iLeft < 0) ? 0 : iLeft;
	iRight = (iRight >= iWidth) ? iWidth - 1 : iRight;
	if(iY < 0 || iY >= this->pPicture->Height())
	{
		return;
	}
	uint *pRow = this->pPicture->Pixels() + iY * iWidth;
	for(int iX = iLeft; iX <= iRight; iX++)
	{
		pRow[iX] = uColor;
	}
}

//A round one around the pixel, iWidth pixels wide.
void Drawing::Dot(int iX, int iY, uint uColor, int iWidth)
{
	if(iWidth <= 1)
	{
		this->pPicture->SetPixel(iX, iY, uColor);
		return;
	}
	//In half pixels, from the middle of the dot.
	const int iFirst = -(iWidth / 2);
	for(int iRow = 0; iRow < iWidth; iRow++)
	{
		const int iDown = 2 * iRow + 1 - iWidth;
		int iSkip = 0;
		while(2 * iSkip < iWidth
			&& (2 * iSkip + 1 - iWidth) * (2 * iSkip + 1 - iWidth) + iDown * iDown > iWidth * iWidth)
		{
			iSkip++;
		}
		this->Span(iY + iFirst + iRow, iX + iFirst + iSkip, iX + iFirst + iWidth - 1 - iSkip, uColor);
	}
}

static int Absolute(int iValue)
{
	return (iValue < 0) ? -iValue : iValue;
}

//Places far outside can not be seen, and would only take time.
static int Near(int iValue)
{
	return (iValue < -IMAGE_MAX_SIZE) ? -IMAGE_MAX_SIZE : (iValue > 2 * IMAGE_MAX_SIZE) ? 2 * IMAGE_MAX_SIZE : iValue;
}

static Rect Around(int iX1, int iY1, int iX2, int iY2)	//Both pixels included.
{
	return Rect((iX1 < iX2) ? iX1 : iX2, (iY1 < iY2) ? iY1 : iY2, Absolute(iX2 - iX1) + 1, Absolute(iY2 - iY1) + 1);
}

void Drawing::Stroke(int iX1, int iY1, int iX2, int iY2, uint uColor, int iWidth)
{
	if(!this->bBegun)
	{
		return;
	}
	iX1 = Near(iX1);
	iY1 = Near(iY1);
	iX2 = Near(iX2);
	iY2 = Near(iY2);
	const Rect rLine = Around(iX1, iY1, iX2, iY2);
	this->Touch(Rect(rLine.iX - iWidth, rLine.iY - iWidth, rLine.iWidth + 2 * iWidth, rLine.iHeight + 2 * iWidth));

	const int iStepX = (iX2 > iX1) ? 1 : -1;
	const int iStepY = (iY2 > iY1) ? 1 : -1;
	const int iAcross = Absolute(iX2 - iX1);
	const int iDown = Absolute(iY2 - iY1);
	int iError = iAcross - iDown;
	while(true)
	{
		this->Dot(iX1, iY1, uColor, iWidth);
		if(iX1 == iX2 && iY1 == iY2)
		{
			break;
		}
		const int iTwice = 2 * iError;
		if(iTwice > -iDown)
		{
			iError -= iDown;
			iX1 += iStepX;
		}
		if(iTwice < iAcross)
		{
			iError += iAcross;
			iY1 += iStepY;
		}
	}
}

//How many pixels of this row are left of an ellipse with this size. The middle of each pixel counts, everything is in half pixels. Every
//row has at least the one or two pixels in the middle, and the one or two rows in the middle have them all, so the ellipse is as large
//as it should be.
static int EllipseSkip(int iRow, int iWidth, int iHeight)
{
	if(iRow == iHeight / 2 || iRow == (iHeight - 1) / 2)
	{
		return 0;
	}
	const si64 iDown = (si64)(2 * iRow + 1 - iHeight) * iWidth;
	const si64 iLimit = (si64)iWidth * iHeight;
	int iLow = 0;
	int iHigh = (iWidth - 1) / 2;
	while(iLow < iHigh)
	{
		const int iMiddle = (iLow + iHigh) / 2;
		const si64 iAcross = (si64)(2 * iMiddle + 1 - iWidth) * iHeight;
		if(iAcross * iAcross + iDown * iDown <= iLimit * iLimit)
		{
			iHigh = iMiddle;
		}
		else{
			iLow = iMiddle + 1;
		}
	}
	return iLow;
}

//The line is inside of rArea: the ellipse without a smaller one in the middle.
void Drawing::Ellipse(const Rect &rArea, uint uColor, int iWidth)
{
	const int iInnerWidth = rArea.iWidth - 2 * iWidth;
	const int iInnerHeight = rArea.iHeight - 2 * iWidth;
	for(int iRow = 0; iRow < rArea.iHeight; iRow++)
	{
		const int iY = rArea.iY + iRow;
		const int iSkip = EllipseSkip(iRow, rArea.iWidth, rArea.iHeight);
		const int iLeft = rArea.iX + iSkip;
		const int iRight = rArea.Right() - 1 - iSkip;
		const int iInnerRow = iRow - iWidth;
		int iHole = rArea.iWidth; //Where the hole starts, from the left of rArea. None.
		if(iInnerWidth > 0 && iInnerRow >= 0 && iInnerRow < iInnerHeight)
		{
			iHole = iWidth + EllipseSkip(iInnerRow, iInnerWidth, iInnerHeight);
			//Always a line on both sides, which reaches the one of the next row outwards: no gaps that a fill gets through.
			const int iOuterRow = (2 * iRow < rArea.iHeight) ? iRow - 1 : iRow + 1;
			const int iOuter = EllipseSkip(iOuterRow, rArea.iWidth, rArea.iHeight);
			iHole = (iHole < iOuter) ? iOuter : iHole;
			iHole = (iHole <= iSkip) ? iSkip + 1 : iHole;
		}
		if(2 * iHole >= rArea.iWidth)
		{
			this->Span(iY, iLeft, iRight, uColor);
		}
		else{
			this->Span(iY, iLeft, rArea.iX + iHole - 1, uColor);
			this->Span(iY, rArea.Right() - iHole, iRight, uColor);
		}
	}
}

void Drawing::Shape(uint uShape, int iX1, int iY1, int iX2, int iY2, uint uColor, int iWidth)
{
	if(!this->bBegun)
	{
		return;
	}
	this->Restore();
	if(uShape == SHAPE_LINE)
	{
		this->Stroke(iX1, iY1, iX2, iY2, uColor, iWidth);
		return;
	}

	const Rect rArea = Around(Near(iX1), Near(iY1), Near(iX2), Near(iY2));
	this->Touch(rArea);
	if(uShape == SHAPE_ELLIPSE)
	{
		this->Ellipse(rArea, uColor, iWidth);
		return;
	}
	for(int iRow = 0; iRow < rArea.iHeight; iRow++)
	{
		const int iY = rArea.iY + iRow;
		if(iRow < iWidth || iRow >= rArea.iHeight - iWidth || 2 * iWidth >= rArea.iWidth)
		{
			this->Span(iY, rArea.iX, rArea.Right() - 1, uColor);
		}
		else{
			this->Span(iY, rArea.iX, rArea.iX + iWidth - 1, uColor);
			this->Span(iY, rArea.Right() - iWidth, rArea.Right() - 1, uColor);
		}
	}
}

//Row by row: each piece of a row that gets the color is looked at above and below for more. What is left to look at is a list of
//places, which grows when it has to.
bool Drawing::Fill(int iX, int iY, uint uColor)
{
	const int iWidth = this->pPicture->Width();
	const int iHeight = this->pPicture->Height();
	uint *pPixels = this->pPicture->Pixels();
	if(!this->bBegun || iX < 0 || iY < 0 || iX >= iWidth || iY >= iHeight || pPixels[iY * iWidth + iX] == uColor)
	{
		return true;
	}
	const uint uOld = pPixels[iY * iWidth + iX];
	uint uRoom = 1024;
	uint uUsed = 0;
	int *pPlaces = (int *)malloc(uRoom * sizeof(int));
	if(!pPlaces)
	{
		return false;
	}
	pPlaces[uUsed++] = iY * iWidth + iX;

	bool bOK = true;
	int iLeftmost = iX;
	int iRightmost = iX;
	int iTop = iY;
	int iBottom = iY;
	while(uUsed > 0 && bOK)
	{
		const int iPlace = pPlaces[--uUsed];
		if(pPixels[iPlace] != uOld)
		{
			continue; //Filled meanwhile.
		}
		const int iRow = iPlace / iWidth;
		uint *pRow = pPixels + iRow * iWidth;
		int iLeft = iPlace % iWidth;
		int iRight = iLeft;
		while(iLeft > 0 && pRow[iLeft - 1] == uOld)
		{
			iLeft--;
		}
		while(iRight < iWidth - 1 && pRow[iRight + 1] == uOld)
		{
			iRight++;
		}
		this->Span(iRow, iLeft, iRight, uColor);
		iLeftmost = (iLeft < iLeftmost) ? iLeft : iLeftmost;
		iRightmost = (iRight > iRightmost) ? iRight : iRightmost;
		iTop = (iRow < iTop) ? iRow : iTop;
		iBottom = (iRow > iBottom) ? iRow : iBottom;

		for(int iSide = -1; iSide <= 1; iSide += 2)
		{
			const int iNext = iRow + iSide;
			if(iNext < 0 || iNext >= iHeight)
			{
				continue;
			}
			const uint *pNext = pPixels + iNext * iWidth;
			for(int iColumn = iLeft; iColumn <= iRight && bOK; iColumn++)
			{
				//The first one of each piece.
				if(pNext[iColumn] != uOld || (iColumn > iLeft && pNext[iColumn - 1] == uOld))
				{
					continue;
				}
				if(uUsed == uRoom)
				{
					int *pMore = (int *)realloc(pPlaces, uRoom * 2 * sizeof(int));
					bOK = (pMore != NULL);
					pPlaces = pMore ? pMore : pPlaces;
					uRoom = pMore ? uRoom * 2 : uRoom;
				}
				if(bOK)
				{
					pPlaces[uUsed++] = iNext * iWidth + iColumn;
				}
			}
		}
	}
	free(pPlaces);
	this->Touch(Rect(iLeftmost, iTop, iRightmost - iLeftmost + 1, iBottom - iTop + 1));
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
