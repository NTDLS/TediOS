////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_LINECHART_CPP_
#define _FORMS_LINECHART_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of LineChart.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "LineChart.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STEP			3		//Pixels between two values.
#define GRID			30
#define HEAD			20		//The room for the text.

#define COLOR_CHART		RGB(16, 24, 34)
#define COLOR_GRID		RGB(36, 52, 70)
#define COLOR_LABEL		RGB(170, 190, 210)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

LineChart::LineChart(void)
{
	this->iNext = 0;
	this->iCount = 0;
	this->sValue[0] = '\0';
	this->SetForeColor(RGB(70, 200, 120));
	this->iWidth = 200;
	this->iHeight = 100;
}

void LineChart::AddValue(int iValue)
{
	this->iValues[this->iNext] = (short)((iValue < 0) ? 0 : (iValue > LINECHART_FULL) ? LINECHART_FULL : iValue);
	this->iNext = (this->iNext + 1) % LINECHART_VALUES;
	this->iCount += (this->iCount < LINECHART_VALUES) ? 1 : 0;
	this->Invalidate();
}

int LineChart::LastValue(void)
{
	return this->iCount ? this->iValues[(this->iNext + LINECHART_VALUES - 1) % LINECHART_VALUES] : 0;
}

void LineChart::SetValueText(const char *sText)
{
	snprintf(this->sValue, sizeof(this->sValue), "%s", sText);
	this->Invalidate();
}

void LineChart::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_CHART);
	const int iBottom = this->iHeight - 2;
	const int iRoom = iBottom - HEAD;
	//The grid moves with the values.
	for(int iX = this->iWidth - 1 - (this->iNext * STEP) % GRID; iX > 0; iX -= GRID)
	{
		pPainter->FillRect(iX, HEAD, 1, iBottom - HEAD, COLOR_GRID);
	}
	for(int iLine = 0; iLine < 4; iLine++)
	{
		pPainter->FillRect(1, HEAD + iRoom * iLine / 4, this->iWidth - 2, 1, COLOR_GRID);
	}

	int iX = this->iWidth - 2;
	int iLastY = 0;
	for(int iValue = 0; iValue < this->iCount && iX > 0; iValue++, iX -= STEP)
	{
		const int iY = iBottom - this->iValues[(this->iNext + LINECHART_VALUES - 1 - iValue) % LINECHART_VALUES] * iRoom / LINECHART_FULL;
		if(iValue)
		{
			//A column for each pixel between the two values, so that the area under the line has no steps.
			for(int iPixel = 0; iPixel < STEP && iX + iPixel > 0; iPixel++)
			{
				const int iTop = iY + (iLastY - iY) * iPixel / STEP;
				pPainter->BlendRect(Rect(iX + iPixel, iTop, 1, iBottom - iTop + 1), this->ForeColor(), 70);
			}
			pPainter->DrawLine(iX, iY, iX + STEP, iLastY, this->ForeColor());
		}
		iLastY = iY;
	}

	char sPercent[16];
	snprintf(sPercent, sizeof(sPercent), "%d%%", (this->LastValue() + 5) * 100 / LINECHART_FULL);
	const char *sRight = this->sValue[0] ? this->sValue : sPercent;
	const int iRight = Painter::TextWidth(sRight);
	pPainter->DrawTextFit(6, 3, this->Text(), COLOR_LABEL, this->iWidth - iRight - 20);
	pPainter->DrawText(this->iWidth - 6 - iRight, 3, sRight, this->ForeColor());
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
