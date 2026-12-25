////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAINT_CONTROLS_CPP_
#define _PAINT_CONTROLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The controls of Paint, see Controls.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Imaging/Icons.h"
#include "Controls.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TOOL_HEIGHT		26
#define WIDTH_HEIGHT	20

#define CELL_SIZE		20		//Of the palette.
#define CELL_ROWS		2
#define CELLS_LEFT		60		//The colors that are used are left of them.
#define CELLS_TOP		4

#define FIRST_COLOR		0xFF000000u
#define SECOND_COLOR	0xFFFFFFFFu

const char *const gToolNames[TOOL_COUNT] = { "&Pencil", "&Eraser", "&Line", "&Rectangle", "Ellip&se", "&Fill", "Pic&k color" };
const int gWidths[WIDTH_COUNT] = { 1, 2, 4, 8, 16 };

//Row by row, the dark ones above the light ones. The last one, 0, is transparent.
static const uint gColors[] = {
	0xFF000000, 0xFF404040, 0xFF808080, 0xFF800000, 0xFF804000, 0xFF808000, 0xFF408000, 0xFF008000, 0xFF008040, 0xFF008080,
	0xFF004080, 0xFF000080, 0xFF400080, 0xFF800080, 0xFF800040,
	0xFFFFFFFF, 0xFFE0E0E0, 0xFFC0C0C0, 0xFFFF0000, 0xFFFF8000, 0xFFFFFF00, 0xFF80FF00, 0xFF00FF00, 0xFF00FF80, 0xFF00FFFF,
	0xFF0080FF, 0xFF0000FF, 0xFF8000FF, 0xFFFF00FF, 0
};
#define COLOR_COUNT		((int)(sizeof(gColors) / sizeof(gColors[0])))
#define CELL_COLUMNS	(COLOR_COUNT / CELL_ROWS)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//PaintView:

PaintView::PaintView(Drawing *pDrawing)
{
	this->pDrawing = pDrawing;
	this->uTool = TOOL_PENCIL;
	this->iLineWidth = 1;
	this->uColors[0] = FIRST_COLOR;
	this->uColors[1] = SECOND_COLOR;
	this->bInside = false;
	this->iPixelX = this->iPixelY = 0;
	this->uButton = 0;
	this->iStartX = this->iStartY = 0;
	this->iLastX = this->iLastY = 0;
}

void PaintView::Refresh(void)
{
	const Rect rChanged = this->pDrawing->Changed();
	if(this->GetImage() != this->pDrawing->Picture())
	{
		this->SetImage(this->pDrawing->Picture()); //Another picture, or another size.
	}
	else{
		this->InvalidateImage(rChanged);
	}
}

void PaintView::Stop(void)
{
	this->uButton = 0;
	if(this->pDrawing->HasBegun())
	{
		this->pDrawing->End();
		this->Refresh();
		this->Drawn.Raise(this);
	}
}

void PaintView::Pick(void)
{
	if(this->bInside)
	{
		this->uColors[(this->uButton == MOUSEBUTTON_RIGHT) ? 1 : 0] = this->pDrawing->Picture()->GetPixel(this->iPixelX, this->iPixelY);
		this->Picked.Raise(this);
	}
}

static int Absolute(int iValue)
{
	return (iValue < 0) ? -iValue : iValue;
}

void PaintView::Draw(bool bFirst, bool bShift)
{
	const uint uColor = this->uColors[(this->uButton == MOUSEBUTTON_RIGHT || this->uTool == TOOL_ERASER) ? 1 : 0];
	int iX = this->iPixelX;
	int iY = this->iPixelY;
	switch(this->uTool)
	{
		case TOOL_PENCIL:
		case TOOL_ERASER:
			this->pDrawing->Stroke(bFirst ? iX : this->iLastX, bFirst ? iY : this->iLastY, iX, iY, uColor, this->iLineWidth);
			this->iLastX = iX;
			this->iLastY = iY;
			break;
		case TOOL_LINE:
		case TOOL_RECTANGLE:
		case TOOL_ELLIPSE:
			if(bShift)
			{
				//A square, a circle, or a line that is level, upright or exactly between.
				const int iAcross = iX - this->iStartX;
				const int iDown = iY - this->iStartY;
				const int iLongest = (Absolute(iAcross) > Absolute(iDown)) ? Absolute(iAcross) : Absolute(iDown);
				const bool bLine = (this->uTool == TOOL_LINE);
				iX = this->iStartX + ((bLine && 2 * Absolute(iAcross) < iLongest) ? 0 : (iAcross < 0) ? -iLongest : iLongest);
				iY = this->iStartY + ((bLine && 2 * Absolute(iDown) < iLongest) ? 0 : (iDown < 0) ? -iLongest : iLongest);
			}
			this->pDrawing->Shape((this->uTool == TOOL_LINE) ? SHAPE_LINE : (this->uTool == TOOL_RECTANGLE) ? SHAPE_RECTANGLE : SHAPE_ELLIPSE,
				this->iStartX, this->iStartY, iX, iY, uColor, this->iLineWidth);
			break;
	}
	this->Refresh();
}

void PaintView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	ImageBox::OnMouseDown(pMouse);
	const uint uPressed = pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT);
	if(this->uButton || !uPressed)
	{
		return; //One at a time.
	}
	this->bInside = this->PixelAt(pMouse->iX, pMouse->iY, &this->iPixelX, &this->iPixelY);
	this->uButton = (uPressed & MOUSEBUTTON_LEFT) ? MOUSEBUTTON_LEFT : MOUSEBUTTON_RIGHT;
	this->iStartX = this->iPixelX;
	this->iStartY = this->iPixelY;
	if(this->uTool == TOOL_PICK)
	{
		this->Pick();
	}
	else if(this->pDrawing->Begin())
	{
		if(this->uTool != TOOL_FILL)
		{
			this->Draw(true, (pMouse->uModifiers & KEYMOD_SHIFT) != 0);
		}
		else if(this->bInside)
		{
			if(!this->pDrawing->Fill(this->iPixelX, this->iPixelY, this->uColors[(this->uButton == MOUSEBUTTON_RIGHT) ? 1 : 0]))
			{
				this->pDrawing->Cancel();
			}
			this->Stop();
		}
	}
}

void PaintView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	this->bInside = this->PixelAt(pMouse->iX, pMouse->iY, &this->iPixelX, &this->iPixelY);
	if(this->uButton && this->uTool == TOOL_PICK)
	{
		this->Pick();
	}
	else if(this->uButton && this->pDrawing->HasBegun())
	{
		this->Draw(false, (pMouse->uModifiers & KEYMOD_SHIFT) != 0);
	}
	this->Moved.Raise(this);
}

void PaintView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(this->uButton && (pMouse->uChanged & this->uButton))
	{
		this->Stop();
	}
}

void PaintView::OnMouseLeave(void)
{
	this->bInside = false;
	this->Moved.Raise(this);
}

bool PaintView::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_ESCAPE && this->pDrawing->HasBegun())
	{
		this->pDrawing->Cancel();
		this->uButton = 0;
		this->Refresh();
		return true;
	}
	return ImageBox::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//ToolBox:

ToolBox::ToolBox(void)
{
	this->uSelected = TOOL_PENCIL;
}

int ToolBox::BoxHeight(void)
{
	return TOOL_COUNT * TOOL_HEIGHT;
}

void ToolBox::Select(uint uTool)
{
	this->uSelected = uTool;
	this->Invalidate();
}

void ToolBox::DrawTool(Painter *pPainter, uint uTool, int iX, int iY)
{
	const Image *pIcon = NULL;
	switch(uTool)
	{
		case TOOL_PENCIL:	pIcon = Icons::Get("Pencil");	break;
		case TOOL_FILL:		pIcon = Icons::Get("Paint1");	break;
		case TOOL_PICK:		pIcon = Icons::Get("Colors");	break;
		case TOOL_ERASER:
			pPainter->FillRect(iX + 1, iY + 5, 14, 7, RGB(240, 150, 160));
			pPainter->FillRect(iX + 1, iY + 5, 5, 7, COLOR_CONTENT);
			pPainter->DrawRect(iX + 1, iY + 5, 14, 7, COLOR_TEXT);
			break;
		case TOOL_LINE:
			pPainter->DrawLine(iX + 2, iY + 13, iX + 13, iY + 2, COLOR_TEXT);
			break;
		case TOOL_RECTANGLE:
			pPainter->DrawRect(iX + 1, iY + 3, 14, 10, COLOR_TEXT);
			break;
		case TOOL_ELLIPSE:
			pPainter->FillCircle(iX + 8, iY + 8, 6, COLOR_TEXT);
			pPainter->FillCircle(iX + 8, iY + 8, 5, (this->uSelected == uTool) ? COLOR_SELECT_DIM : COLOR_FACE);
			break;
	}
	if(pIcon)
	{
		pPainter->DrawImage(iX, iY, pIcon);
	}
}

void ToolBox::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	for(uint uTool = 0; uTool < TOOL_COUNT; uTool++)
	{
		const int iTop = (int)uTool * TOOL_HEIGHT;
		if(uTool == this->uSelected)
		{
			pPainter->FillRect(0, iTop, this->iWidth, TOOL_HEIGHT - 2, COLOR_SELECT_DIM);
			pPainter->DrawRect(0, iTop, this->iWidth, TOOL_HEIGHT - 2, COLOR_SELECT);
		}
		this->DrawTool(pPainter, uTool, 5, iTop + 4);
		pPainter->DrawMnemonic(26, iTop + (TOOL_HEIGHT - 2 - Painter::LineHeight()) / 2, gToolNames[uTool], COLOR_TEXT);
	}
}

void ToolBox::OnMouseDown(const MOUSEEVENT *pMouse)
{
	const int iTool = pMouse->iY / TOOL_HEIGHT;
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && pMouse->iY >= 0 && iTool < TOOL_COUNT)
	{
		this->Select((uint)iTool);
		this->Changed.Raise(this);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//WidthBox:

WidthBox::WidthBox(void)
{
	this->iSelected = 0;
}

int WidthBox::BoxHeight(void)
{
	return WIDTH_COUNT * WIDTH_HEIGHT + 2;
}

void WidthBox::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_CONTENT);
	for(int iIndex = 0; iIndex < WIDTH_COUNT; iIndex++)
	{
		const int iTop = 1 + iIndex * WIDTH_HEIGHT;
		const bool bSelected = (iIndex == this->iSelected);
		if(bSelected)
		{
			pPainter->FillRect(1, iTop, this->iWidth - 2, WIDTH_HEIGHT, COLOR_SELECT);
		}
		pPainter->FillRect(8, iTop + (WIDTH_HEIGHT - gWidths[iIndex]) / 2, this->iWidth - 16, gWidths[iIndex],
			bSelected ? COLOR_SELECT_TEXT : COLOR_TEXT);
	}
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
}

void WidthBox::OnMouseDown(const MOUSEEVENT *pMouse)
{
	const int iIndex = (pMouse->iY - 1) / WIDTH_HEIGHT;
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && pMouse->iY >= 1 && iIndex < WIDTH_COUNT)
	{
		this->iSelected = iIndex;
		this->Invalidate();
		this->Changed.Raise(this);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Palette:

Palette::Palette(void)
{
	this->uColors[0] = FIRST_COLOR;
	this->uColors[1] = SECOND_COLOR;
}

int Palette::BoxHeight(void)
{
	return CELL_ROWS * CELL_SIZE + 2 * CELLS_TOP;
}

void Palette::SetColors(uint uFirst, uint uSecond)
{
	this->uColors[0] = uFirst;
	this->uColors[1] = uSecond;
	this->Invalidate();
}

Rect Palette::CellRect(int iCell)
{
	return Rect(CELLS_LEFT + (iCell % CELL_COLUMNS) * CELL_SIZE, CELLS_TOP + (iCell / CELL_COLUMNS) * CELL_SIZE, CELL_SIZE - 2, CELL_SIZE - 2);
}

//Gray and white squares under what is transparent.
void Palette::DrawColor(Painter *pPainter, const Rect &rArea, uint uColor)
{
	const int iHalfWidth = rArea.iWidth / 2;
	const int iHalfHeight = rArea.iHeight / 2;
	pPainter->FillRect(rArea, COLOR_CONTENT);
	pPainter->FillRect(rArea.iX, rArea.iY, iHalfWidth, iHalfHeight, COLOR_BORDER);
	pPainter->FillRect(rArea.iX + iHalfWidth, rArea.iY + iHalfHeight, rArea.iWidth - iHalfWidth, rArea.iHeight - iHalfHeight, COLOR_BORDER);
	Image One;
	if(One.Create(1, 1, uColor))
	{
		pPainter->DrawImage(rArea, &One);
	}
	pPainter->DrawRect(rArea, COLOR_FRAME);
}

void Palette::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	DrawColor(pPainter, Rect(24, 18, 24, 24), this->uColors[1]);
	DrawColor(pPainter, Rect(10, 6, 24, 24), this->uColors[0]);
	for(int iCell = 0; iCell < COLOR_COUNT; iCell++)
	{
		DrawColor(pPainter, CellRect(iCell), gColors[iCell]);
	}
}

void Palette::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		return;
	}
	for(int iCell = 0; iCell < COLOR_COUNT; iCell++)
	{
		if(CellRect(iCell).Contains(pMouse->iX, pMouse->iY))
		{
			this->uColors[(pMouse->uChanged & MOUSEBUTTON_LEFT) ? 0 : 1] = gColors[iCell];
			this->Invalidate();
			this->Changed.Raise(this);
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//SizeForm:

SizeForm::SizeForm(void)
{
	char sText[48];
	this->iNewWidth = 0;
	this->iNewHeight = 0;
	this->SetText("Picture size");
	this->SetBorderStyle(FORMBORDER_FIXED);
	this->SetCanMinimize(false);
	this->SetCanMaximize(false);
	this->SetShowInTaskbar(false);
	this->SetClientSize(260, 146);

	this->WidthLabel.SetText("Width:");
	this->WidthLabel.SetLocation(14, 19);
	this->Add(&this->WidthLabel);
	this->WidthText.SetBounds(90, 14, 80, 24);
	this->WidthText.SetMaxLength(5);
	this->Add(&this->WidthText);
	this->HeightLabel.SetText("Height:");
	this->HeightLabel.SetLocation(14, 49);
	this->Add(&this->HeightLabel);
	this->HeightText.SetBounds(90, 44, 80, 24);
	this->HeightText.SetMaxLength(5);
	this->Add(&this->HeightText);
	snprintf(sText, sizeof(sText), "In pixels, 1 to %d.", IMAGE_MAX_SIZE);
	this->Hint.SetText(sText);
	this->Hint.SetLocation(14, 78);
	this->Add(&this->Hint);

	this->Ok.SetText("OK");
	this->Ok.SetBounds(78, 106, 80, 26);
	this->Ok.Click.Add(this, &SizeForm::OnOk);
	this->Add(&this->Ok);
	this->Cancel.SetText("Cancel");
	this->Cancel.SetBounds(166, 106, 80, 26);
	this->Cancel.SetDialogResult(DIALOG_CANCEL);
	this->Add(&this->Cancel);
	this->SetAcceptButton(&this->Ok);
	this->SetCancelButton(&this->Cancel);
}

bool SizeForm::Ask(Form *pOwner, int *pWidth, int *pHeight)
{
	char sText[16];
	snprintf(sText, sizeof(sText), "%d", *pWidth);
	this->WidthText.SetText(sText);
	this->WidthText.SelectAll();
	snprintf(sText, sizeof(sText), "%d", *pHeight);
	this->HeightText.SetText(sText);
	this->HeightText.SelectAll();
	this->WidthText.Focus();
	if(this->ShowDialog(pOwner) != DIALOG_OK)
	{
		return false;
	}
	*pWidth = this->iNewWidth;
	*pHeight = this->iNewHeight;
	return true;
}

//0 if it is not a number from 1 to IMAGE_MAX_SIZE.
static int SizeOf(const char *sText)
{
	int iValue = 0;
	for(; *sText; sText++)
	{
		if(*sText < '0' || *sText > '9')
		{
			return 0;
		}
		iValue = iValue * 10 + (*sText - '0');
	}
	return (iValue <= IMAGE_MAX_SIZE) ? iValue : 0;
}

void SizeForm::OnOk(Component *pSender)
{
	this->iNewWidth = SizeOf(this->WidthText.Text());
	this->iNewHeight = SizeOf(this->HeightText.Text());
	if(!this->iNewWidth || !this->iNewHeight)
	{
		MessageBox::Show(this, this->Hint.Text(), this->Text(), MB_OK, ICON_WARNING);
		TextBox *pWrong = !this->iNewWidth ? &this->WidthText : &this->HeightText;
		pWrong->SelectAll();
		pWrong->Focus();
		return;
	}
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
