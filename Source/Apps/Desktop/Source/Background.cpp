////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_BACKGROUND_CPP_
#define _DESKTOP_BACKGROUND_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The background of Desktop and its icons, see Desktop.h. The icons are on a grid of cells, in columns from the top
        left. Where each one is, is kept in AppData\Desktop\Layout.yaml by the name of its file:

            icons:
              - file: "Computer.lnk"
                column: 0
                row: 0

    A file of Contents that is not in it gets the first free cell, from the top of the first column. A dragged icon
        goes to the cell under its middle; an icon that was there gets the cell that the dragged one came from.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/Text.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CELL_WIDTH			88
#define CELL_HEIGHT			84
#define GRID_MARGIN			8
#define ICON_TOP			6		//In the cell.
#define LABEL_TOP			44
#define LABEL_WIDTH			(CELL_WIDTH - 6)
#define DRAG_START			4		//Pixels the mouse moves before an icon is dragged.
#define DRAG_OPACITY		160
#define CHECK_INTERVAL		2000	//Milliseconds between looks at Contents.

#define COLOR_ICON_SELECTED	RGB(88, 136, 176)
#define COLOR_LABEL			RGB(255, 255, 255)
#define COLOR_LABEL_SHADOW	RGB(16, 32, 48)
#define COLOR_DROP			RGB(200, 220, 240)
#define NAME_CONTRAST		64		//How much lighter the name in the corner is than the desktop, or darker on a light one.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

IconView::IconView(Taskbar *pTaskbar)
{
	this->pTaskbar = pTaskbar;
	this->pEntries = NULL;
	this->uCount = 0;
	this->iSelected = -1;
	this->uSignature = 0;
	this->bPressed = false;
	this->bDragging = false;
	this->iPressX = this->iPressY = 0;
	this->iMouseX = this->iMouseY = 0;
	this->iGrabX = this->iGrabY = 0;
	this->iPressedEntry = -1;
	this->uSettingsSize = 0;
	memset(&this->SettingsTime, 0, sizeof(this->SettingsTime));
	this->SetBackColor(COLOR_DESKTOP);
	this->CheckSettings();
	this->SetTabStop(true);

	this->Menu.Add("&Open", this, &IconView::OnOpen);
	this->OpenWith.AddTo(&this->Menu);
	this->OpenWith.Chosen.Add(this, &IconView::OnOpenWith);

	this->EmptyMenu.Add("&Preferences...", this, &IconView::OnPreferences);
	pTaskbar->SettingsSaved.Add(this, &IconView::OnSettingsSaved);

	this->Checker.SetInterval(CHECK_INTERVAL);
	this->Checker.Tick.Add(this, &IconView::OnCheck);
	this->Checker.Start();
}

IconView::~IconView(void)
{
	DesktopFiles::FreeEntries(this->pEntries, this->uCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int IconView::Columns(void)
{
	const int iColumns = (this->Width() - 2 * GRID_MARGIN) / CELL_WIDTH;
	return (iColumns > 0) ? iColumns : 1;
}

int IconView::Rows(void)
{
	const int iRows = (this->Height() - 2 * GRID_MARGIN) / CELL_HEIGHT;
	return (iRows > 0) ? iRows : 1;
}

Rect IconView::CellRect(int iColumn, int iRow)
{
	return Rect(GRID_MARGIN + iColumn * CELL_WIDTH, GRID_MARGIN + iRow * CELL_HEIGHT, CELL_WIDTH, CELL_HEIGHT);
}

int IconView::EntryInCell(int iColumn, int iRow)
{
	for(uint i = 0; i < this->uCount; i++)
	{
		if(this->pEntries[i].iColumn == iColumn && this->pEntries[i].iRow == iRow)
		{
			return (int)i;
		}
	}
	return -1;
}

int IconView::EntryAt(int iX, int iY)
{
	if(iX < GRID_MARGIN || iY < GRID_MARGIN)
	{
		return -1;
	}
	const int iColumn = (iX - GRID_MARGIN) / CELL_WIDTH;
	const int iRow = (iY - GRID_MARGIN) / CELL_HEIGHT;
	const int iEntry = this->EntryInCell(iColumn, iRow);
	if(iEntry < 0)
	{
		return -1;
	}
	//The icon and its label, not the empty sides of the cell.
	const Rect rCell = this->CellRect(iColumn, iRow);
	const int iInX = iX - rCell.iX;
	return (iInX >= 4 && iInX < CELL_WIDTH - 4) ? iEntry : -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IconView::Place(void)
{
	const int iColumns = this->Columns();
	const int iRows = this->Rows();
	for(uint i = 0; i < this->uCount; i++)
	{
		DesktopEntry *pEntry = &this->pEntries[i];
		if(pEntry->iColumn >= 0)
		{
			continue;
		}
		//The last cell when the screen is full: icons on top of each other are better than none.
		pEntry->iColumn = iColumns - 1;
		pEntry->iRow = iRows - 1;
		bool bFound = false;
		for(int iColumn = 0; iColumn < iColumns && !bFound; iColumn++)
		{
			for(int iRow = 0; iRow < iRows && !bFound; iRow++)
			{
				if(this->EntryInCell(iColumn, iRow) < 0)
				{
					pEntry->iColumn = iColumn;
					pEntry->iRow = iRow;
					bFound = true;
				}
			}
		}
	}
}

void IconView::LoadLayout(void)
{
	char sPath[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_LAYOUT, sPath);
	DataDocument Layout;
	if(!Layout.Load(sPath))
	{
		return; //Not there yet: every icon gets the first free cell.
	}
	const uint uIcons = Layout.Count("icons");
	for(uint uIcon = 0; uIcon < uIcons; uIcon++)
	{
		char sKey[32];
		snprintf(sKey, sizeof(sKey), "icons[%u].file", uIcon);
		const char *sFile = Layout.GetText(sKey, NULL);
		snprintf(sKey, sizeof(sKey), "icons[%u].column", uIcon);
		const int iColumn = Layout.GetInt(sKey, -1);
		snprintf(sKey, sizeof(sKey), "icons[%u].row", uIcon);
		const int iRow = Layout.GetInt(sKey, -1);
		//A place that is off the screen now, or taken, is given again.
		if(!sFile || iColumn < 0 || iRow < 0 || iColumn >= this->Columns() || iRow >= this->Rows()
			|| this->EntryInCell(iColumn, iRow) >= 0)
		{
			continue;
		}
		for(uint i = 0; i < this->uCount; i++)
		{
			if(this->pEntries[i].iColumn < 0 && strcmpi(this->pEntries[i].sFile, sFile) == 0)
			{
				this->pEntries[i].iColumn = iColumn;
				this->pEntries[i].iRow = iRow;
				break;
			}
		}
	}
}

//A name in double quotes, for YAML.
static void AddQuoted(char *sOut, uint uSize, const char *sText)
{
	uint uAt = strlen(sOut);
	if(uAt + 1 < uSize) sOut[uAt++] = '"';
	for(; *sText && uAt + 3 < uSize; sText++)
	{
		if(*sText == '"' || *sText == '\\')
		{
			sOut[uAt++] = '\\';
		}
		sOut[uAt++] = *sText;
	}
	if(uAt + 1 < uSize) sOut[uAt++] = '"';
	sOut[uAt] = '\0';
}

bool IconView::SaveLayout(void)
{
	char sPath[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_LAYOUT, sPath);

	const uint uSize = 256 + this->uCount * (FILE_MAX_NAME * 2 + 64);
	char *sText = (char *)malloc(uSize);
	if(!sText)
	{
		return false;
	}
	strcpy(sText, "# Where Desktop displays the icons of Contents: the column and the row of each, from 0.\r\n"
		"# Desktop writes this file when an icon is moved.\r\nicons:\r\n");
	for(uint i = 0; i < this->uCount; i++)
	{
		const DesktopEntry *pEntry = &this->pEntries[i];
		strcat(sText, "  - file: ");
		AddQuoted(sText, uSize, pEntry->sFile);
		const uint uAt = strlen(sText);
		snprintf(sText + uAt, uSize - uAt, "\r\n    column: %d\r\n    row: %d\r\n", pEntry->iColumn, pEntry->iRow);
	}

	FileSystem::DeleteFile(sPath);
	File Output;
	const uint uLength = strlen(sText);
	const bool bSaved = Output.Open(sPath, FILE_WRITE | FILE_CREATE) && Output.Write(sText, uLength) == uLength;
	if(!bSaved)
	{
		printf("Desktop: %s could not be written: %s\n", sPath, FileSystem::LastErrorText());
	}
	free(sText);
	return bSaved;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IconView::Reload(bool bSave)
{
	//The selection stays on the same file.
	char sSelected[FILE_MAX_NAME];
	sSelected[0] = '\0';
	if(this->iSelected >= 0)
	{
		strcpy(sSelected, this->pEntries[this->iSelected].sFile);
	}

	DesktopFiles::FreeEntries(this->pEntries, this->uCount);
	char sDirectory[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_CONTENTS, sDirectory);
	this->pEntries = DesktopFiles::ReadEntries(sDirectory, ICONS_LARGE, &this->uCount);
	this->uSignature = DesktopFiles::Signature(DESKTOP_CONTENTS);
	this->LoadLayout();

	bool bNew = false;
	this->iSelected = -1;
	for(uint i = 0; i < this->uCount; i++)
	{
		bNew = bNew || this->pEntries[i].iColumn < 0;
		if(sSelected[0] && strcmpi(this->pEntries[i].sFile, sSelected) == 0)
		{
			this->iSelected = (int)i;
		}
	}
	this->Place();
	if(bNew && bSave)
	{
		this->SaveLayout(); //So they stay where they are when others come or go.
	}
	this->bPressed = false;
	this->bDragging = false;
	this->iPressedEntry = -1;
	this->Invalidate();
}

void IconView::OnPreferences(Component *pSender)
{
	this->pTaskbar->OpenPreferences();
}

void IconView::OnSettingsSaved(Component *pSender)
{
	this->CheckSettings();
}

void IconView::OnCheck(Component *pSender)
{
	this->CheckSettings();
	if(!this->bPressed && DesktopFiles::Signature(DESKTOP_CONTENTS) != this->uSignature)
	{
		this->Reload();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The label in up to two lines that fit: broken at a space when it can be.
static uint FirstLineLength(const char *sLabel)
{
	if(Painter::TextWidth(sLabel) <= LABEL_WIDTH)
	{
		return strlen(sLabel);
	}
	char sLine[FILE_MAX_NAME];
	uint uFit = 0;
	uint uSpace = 0;
	for(uint uLength = 1; sLabel[uLength - 1]; uLength++)
	{
		memcpy(sLine, sLabel, uLength);
		sLine[uLength] = '\0';
		if(Painter::TextWidth(sLine) > LABEL_WIDTH)
		{
			break;
		}
		uFit = uLength;
		if(sLabel[uLength] == ' ')
		{
			uSpace = uLength;
		}
	}
	return uSpace ? uSpace : (uFit ? uFit : 1);
}

void IconView::DrawEntry(Painter *pPainter, const DesktopEntry *pEntry, int iX, int iY, bool bSelected, uint uOpacity)
{
	const int iIconX = iX + (CELL_WIDTH - ICONS_LARGE) / 2;
	if(bSelected)
	{
		pPainter->FillRect(iIconX - 4, iY + ICON_TOP - 4, ICONS_LARGE + 8, ICONS_LARGE + 8, COLOR_ICON_SELECTED);
	}
	if(pEntry->pIcon)
	{
		pPainter->DrawImage(Rect(iIconX, iY + ICON_TOP, ICONS_LARGE, ICONS_LARGE), pEntry->pIcon, uOpacity);
	}

	char sFirst[FILE_MAX_NAME];
	const uint uFirst = FirstLineLength(pEntry->sLabel);
	memcpy(sFirst, pEntry->sLabel, uFirst);
	sFirst[uFirst] = '\0';
	const char *sRest = pEntry->sLabel + uFirst;
	while(*sRest == ' ')
	{
		sRest++;
	}
	const char *sLines[2] = { sFirst, sRest };
	for(int iLine = 0; iLine < 2 && sLines[iLine][0]; iLine++)
	{
		int iWidth = Painter::TextWidth(sLines[iLine]);
		iWidth = (iWidth > LABEL_WIDTH) ? LABEL_WIDTH : iWidth;
		const int iTextX = iX + (CELL_WIDTH - iWidth) / 2;
		const int iTextY = iY + LABEL_TOP + iLine * Painter::LineHeight();
		if(bSelected)
		{
			pPainter->FillRect(iTextX - 2, iTextY, iWidth + 4, Painter::LineHeight(), COLOR_SELECT);
		}
		else
		{
			pPainter->DrawTextFit(iTextX + 1, iTextY + 1, sLines[iLine], COLOR_LABEL_SHADOW, LABEL_WIDTH);
		}
		pPainter->DrawTextFit(iTextX, iTextY, sLines[iLine], COLOR_LABEL, LABEL_WIDTH);
	}
}

//The color of the name in the corner.
static uint NameColor(uint uBack)
{
	const bool bLight = ((uBack >> 16) & 0xFF) + ((uBack >> 8) & 0xFF) + (uBack & 0xFF) > 3 * 160;
	uint uColor = 0;
	for(int iShift = 0; iShift <= 16; iShift += 8)
	{
		int iPart = (int)((uBack >> iShift) & 0xFF) + (bLight ? -NAME_CONTRAST : NAME_CONTRAST);
		iPart = (iPart < 0) ? 0 : (iPart > 255) ? 255 : iPart;
		uColor |= (uint)iPart << iShift;
	}
	return uColor;
}

void IconView::CheckSettings(void)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	DesktopFiles::Directory(DESKTOP_SETTINGS, sPath);
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		memset(&Info, 0, sizeof(Info));
	}
	if(Info.uSize != this->uSettingsSize || memcmp(&Info.Modified, &this->SettingsTime, sizeof(this->SettingsTime)) != 0)
	{
		this->uSettingsSize = Info.uSize;
		this->SettingsTime = Info.Modified;
		this->SetBackColor(DesktopFiles::Color());
		this->Invalidate();
	}
}

void IconView::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->BackColor());
	const char *sName = "TediOS Desktop";
	pPainter->DrawText(this->iWidth - Painter::TextWidth(sName) - 12, this->iHeight - Painter::LineHeight() - 8, sName,
		NameColor(this->BackColor()));

	for(uint i = 0; i < this->uCount; i++)
	{
		const DesktopEntry *pEntry = &this->pEntries[i];
		const Rect rCell = this->CellRect(pEntry->iColumn, pEntry->iRow);
		const bool bDragged = this->bDragging && (int)i == this->iSelected;
		this->DrawEntry(pPainter, pEntry, rCell.iX, rCell.iY, (int)i == this->iSelected && !bDragged, bDragged ? 96 : 255);
	}

	if(this->bDragging && this->iSelected >= 0)
	{
		//Where it would go, and the icon itself under the mouse.
		const int iX = this->iMouseX - this->iGrabX;
		const int iY = this->iMouseY - this->iGrabY;
		int iColumn = (iX + CELL_WIDTH / 2 - GRID_MARGIN) / CELL_WIDTH;
		int iRow = (iY + CELL_HEIGHT / 2 - GRID_MARGIN) / CELL_HEIGHT;
		iColumn = (iColumn < 0) ? 0 : (iColumn >= this->Columns()) ? this->Columns() - 1 : iColumn;
		iRow = (iRow < 0) ? 0 : (iRow >= this->Rows()) ? this->Rows() - 1 : iRow;
		const Rect rTarget = this->CellRect(iColumn, iRow);
		pPainter->DrawRect(rTarget.iX + 2, rTarget.iY + 2, CELL_WIDTH - 4, CELL_HEIGHT - 4, COLOR_DROP);
		this->DrawEntry(pPainter, &this->pEntries[this->iSelected], iX, iY, false, DRAG_OPACITY);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IconView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Focus();
	if(this->bPressed || !(pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		return;
	}
	const int iEntry = this->EntryAt(pMouse->iX, pMouse->iY);
	if(iEntry != this->iSelected)
	{
		this->iSelected = iEntry;
		this->Invalidate();
	}
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return; //The menu opens when the right button is released.
	}
	this->iPressedEntry = iEntry;
	this->bPressed = (iEntry >= 0);
	this->iPressX = this->iMouseX = pMouse->iX;
	this->iPressY = this->iMouseY = pMouse->iY;
	if(iEntry >= 0)
	{
		const Rect rCell = this->CellRect(this->pEntries[iEntry].iColumn, this->pEntries[iEntry].iRow);
		this->iGrabX = pMouse->iX - rCell.iX;
		this->iGrabY = pMouse->iY - rCell.iY;
	}
}

void IconView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(!this->bPressed || !(pMouse->uButtons & MOUSEBUTTON_LEFT))
	{
		return;
	}
	this->iMouseX = pMouse->iX;
	this->iMouseY = pMouse->iY;
	const int iDeltaX = pMouse->iX - this->iPressX;
	const int iDeltaY = pMouse->iY - this->iPressY;
	if(!this->bDragging && iDeltaX * iDeltaX + iDeltaY * iDeltaY >= DRAG_START * DRAG_START)
	{
		this->bDragging = true;
		this->iPressedEntry = -1; //A drag is not the first click of a double click.
	}
	if(this->bDragging)
	{
		this->Invalidate();
	}
}

void IconView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if((pMouse->uChanged & MOUSEBUTTON_RIGHT) && !this->bPressed && this->iSelected >= 0
		&& this->EntryAt(pMouse->iX, pMouse->iY) == this->iSelected)
	{
		const DesktopEntry *pEntry = &this->pEntries[this->iSelected];
		this->OpenWith.SetFile(this->FindForm(), (pEntry->uKind == ENTRY_DIRECTORY) ? NULL : pEntry->sPath);
		this->Menu.Show(this, pMouse->iX, pMouse->iY);
		return;
	}
	if((pMouse->uChanged & MOUSEBUTTON_RIGHT) && !this->bPressed && this->iSelected < 0 && this->EntryAt(pMouse->iX, pMouse->iY) < 0)
	{
		this->EmptyMenu.Show(this, pMouse->iX, pMouse->iY);
		return;
	}
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return;
	}
	const bool bWasDragging = this->bDragging;
	this->bPressed = false;
	this->bDragging = false;
	if(!bWasDragging || this->iSelected < 0)
	{
		return;
	}

	//To the cell under the middle of the icon. One that was there takes the place of the dragged one.
	DesktopEntry *pEntry = &this->pEntries[this->iSelected];
	const int iX = pMouse->iX - this->iGrabX;
	const int iY = pMouse->iY - this->iGrabY;
	int iColumn = (iX + CELL_WIDTH / 2 - GRID_MARGIN) / CELL_WIDTH;
	int iRow = (iY + CELL_HEIGHT / 2 - GRID_MARGIN) / CELL_HEIGHT;
	iColumn = (iColumn < 0) ? 0 : (iColumn >= this->Columns()) ? this->Columns() - 1 : iColumn;
	iRow = (iRow < 0) ? 0 : (iRow >= this->Rows()) ? this->Rows() - 1 : iRow;
	if(iColumn != pEntry->iColumn || iRow != pEntry->iRow)
	{
		const int iOther = this->EntryInCell(iColumn, iRow);
		if(iOther >= 0)
		{
			this->pEntries[iOther].iColumn = pEntry->iColumn;
			this->pEntries[iOther].iRow = pEntry->iRow;
		}
		pEntry->iColumn = iColumn;
		pEntry->iRow = iRow;
		this->SaveLayout();
	}
	this->Invalidate();
}

void IconView::OnOpen(Component *pSender)
{
	if(this->iSelected >= 0)
	{
		DesktopFiles::Open(&this->pEntries[this->iSelected], this->FindForm(), this->pTaskbar);
	}
}

void IconView::OnOpenWith(Component *pSender)
{
	DesktopFiles::OpenWith(this->OpenWith.ApplicationPath(), this->OpenWith.File(), this->FindForm(), this->pTaskbar);
}

void IconView::OnDoubleClick(void)
{
	const int iEntry = this->iPressedEntry;
	this->iPressedEntry = -1;
	if(iEntry >= 0 && iEntry == this->iSelected)
	{
		DesktopFiles::Open(&this->pEntries[iEntry], this->FindForm(), this->pTaskbar);
	}
	Control::OnDoubleClick();
}

bool IconView::OnKeyDown(const KEYPRESS *pKey)
{
	switch(pKey->uKey)
	{
		case KEY_RETURN:
			if(this->iSelected >= 0)
			{
				DesktopFiles::Open(&this->pEntries[this->iSelected], this->FindForm(), this->pTaskbar);
			}
			return true;
		case KEY_F5:
			this->Reload();
			return true;
		case KEY_ESCAPE:
			if(this->bDragging)
			{
				this->bDragging = false;
				this->bPressed = false;
				this->Invalidate();
			}
			return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Background::Background(Taskbar *pTaskbar)
	: View(pTaskbar)
{
	this->SetText("Desktop");
	this->SetBorderStyle(FORMBORDER_NONE);
	this->SetLayer(WINDOW_BOTTOM);
	this->SetShowInTaskbar(false);
	this->SetCanClose(false);
	this->SetMinimumSize(1, 1);
	this->Add(&this->View);
}

void Background::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->View.BackColor());
}

void Background::OnResize(void)
{
	Form::OnResize();
	const Rect rClient = this->ClientRect();
	this->View.SetBounds(0, 0, rClient.iWidth, rClient.iHeight);
}

//The icons that are off the screen now get another place. Layout.yaml keeps the old one, for when the larger size comes back.
void Background::OnScreenSize(void)
{
	const Rect rWork = Application::WorkArea();
	this->SetBounds(rWork.iX, rWork.iY, rWork.iWidth, rWork.iHeight);
	this->View.Reload(false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
