////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAINT_PAINTFORM_CPP_
#define _PAINT_PAINTFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PaintForm, see PaintForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/ImageWriter/ImageWriter.h"

#include "PaintForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NEW_WIDTH		640
#define NEW_HEIGHT		400
#define NEW_COLOR		0xFFFFFFFFu

#define TOOLS_WIDTH		120
#define MARGIN			4

static const char *sKeysText =
	"The left button draws with the first color, the right button with the second. The eraser uses the second color. Shift makes "
	"squares, circles and straight lines. Esc stops what is being drawn.\n"
	"\n"
	"Click a color with the left or the right button to choose it. The last one, with gray squares, is transparent.\n"
	"\n"
	"P, E, L, R, S, F and K choose a tool. + and - zoom, 1 displays the actual size, and the wheel zooms with Ctrl. The arrows scroll.\n"
	"\n"
	"Ctrl+Z undoes, Ctrl+Y redoes. Ctrl+N, Ctrl+O and Ctrl+S: new, open and save.";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PaintForm::PaintForm(void)
	: View(&this->Work)
{
	this->sPath[0] = '\0';
	this->SetSize(800, 560);
	this->SetMinimumSize(480, 430);

	ContextMenu *pFile = this->Menu.Add("&File");
	pFile->Add("&New", this, &PaintForm::OnNew)->SetShortcut(KEY_N, KEYMOD_CTRL);
	pFile->Add("&Open...", this, &PaintForm::OnOpen)->SetShortcut(KEY_O, KEYMOD_CTRL);
	pFile->Add("&Save", this, &PaintForm::OnSave)->SetShortcut(KEY_S, KEYMOD_CTRL);
	pFile->Add("Save &as...", this, &PaintForm::OnSaveAs);
	pFile->AddSeparator();
	pFile->Add("E&xit", this, &PaintForm::OnExit);

	ContextMenu *pEdit = this->Menu.Add("&Edit");
	pEdit->Opening.Add(this, &PaintForm::OnEditOpening);
	this->UndoItem = pEdit->Add("&Undo", this, &PaintForm::OnUndo);
	this->UndoItem->SetShortcut(KEY_Z, KEYMOD_CTRL);
	this->RedoItem = pEdit->Add("&Redo", this, &PaintForm::OnRedo);
	this->RedoItem->SetShortcut(KEY_Y, KEYMOD_CTRL);
	pEdit->AddSeparator();
	pEdit->Add("Picture &size...", this, &PaintForm::OnSize);

	ContextMenu *pView = this->Menu.Add("&View");
	pView->Add("Zoom &in", this, &PaintForm::OnZoomIn);
	pView->Add("Zoom &out", this, &PaintForm::OnZoomOut);
	pView->Add("&Actual size", this, &PaintForm::OnActual);

	static const uint gKeys[TOOL_COUNT] = { KEY_P, KEY_E, KEY_L, KEY_R, KEY_S, KEY_F, KEY_K };
	ContextMenu *pTools = this->Menu.Add("&Tools");
	pTools->Opening.Add(this, &PaintForm::OnToolsOpening);
	for(int iTool = 0; iTool < TOOL_COUNT; iTool++)
	{
		this->ToolItems[iTool] = pTools->Add(gToolNames[iTool], this, &PaintForm::OnToolItem);
		this->ToolItems[iTool]->SetShortcut(gKeys[iTool], 0);
	}

	ContextMenu *pHelp = this->Menu.Add("&Help");
	pHelp->Add("&Keys", this, &PaintForm::OnKeys)->SetShortcut(KEY_F1, 0);
	pHelp->AddSeparator();
	pHelp->Add("&About " TOS_APP_NAME, this, &PaintForm::OnAbout);
	this->SetMainMenu(&this->Menu);

	this->iPlacePanel = this->Status.AddPanel(100);
	this->iSizePanel = this->Status.AddPanel(110);
	this->iZoomPanel = this->Status.AddPanel(60);
	this->SetStatusBar(&this->Status);

	const Rect rContent = this->ContentRect();
	const int iPaletteHeight = Palette::BoxHeight();
	this->Tools.SetBounds(MARGIN, rContent.iY + MARGIN, TOOLS_WIDTH - 2 * MARGIN, ToolBox::BoxHeight());
	this->Tools.Changed.Add(this, &PaintForm::OnToolChanged);
	this->Add(&this->Tools);
	this->Widths.SetBounds(MARGIN, rContent.iY + 2 * MARGIN + ToolBox::BoxHeight(), TOOLS_WIDTH - 2 * MARGIN, WidthBox::BoxHeight());
	this->Widths.Changed.Add(this, &PaintForm::OnWidthChanged);
	this->Add(&this->Widths);
	this->Colors.SetBounds(0, rContent.Bottom() - iPaletteHeight, rContent.iWidth, iPaletteHeight);
	this->Colors.SetAnchor(ANCHOR_LEFT | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Colors.Changed.Add(this, &PaintForm::OnColorsChanged);
	this->Add(&this->Colors);

	this->View.SetBounds(TOOLS_WIDTH, rContent.iY, rContent.iWidth - TOOLS_WIDTH, rContent.iHeight - iPaletteHeight);
	this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->View.Moved.Add(this, &PaintForm::OnMoved);
	this->View.ZoomChanged.Add(this, &PaintForm::OnMoved);
	this->View.Drawn.Add(this, &PaintForm::OnDrawn);
	this->View.Picked.Add(this, &PaintForm::OnPicked);
	this->Add(&this->View);
	this->View.Focus();
	this->UpdateTitle();
}

void PaintForm::Start(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	this->NewPicture();
	if(!sPath[0] || !FullPath(sPath, sFull))
	{
		return;
	}
	if(!FileSystem::GetFileInfo(sFull, &Info) && ImageWriter::CanSave(sFull))
	{
		strcpy(this->sPath, sFull); //A new picture, saved there.
		this->UpdateTitle();
		return;
	}
	this->LoadFile(sFull);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The title and the status bar:

const char *PaintForm::FileName(void)
{
	return this->sPath[0] ? this->sPath + LastIndexOf(this->sPath, '\\') + 1 : "Untitled";
}

void PaintForm::UpdateTitle(void)
{
	char sTitle[FILE_MAX_NAME + 16];
	snprintf(sTitle, sizeof(sTitle), "%s%s - Paint", this->Work.IsModified() ? "*" : "", this->FileName());
	if(strcmp(sTitle, this->Text()) != 0)
	{
		this->SetText(sTitle);
	}
}

void PaintForm::UpdateStatus(void)
{
	char sText[48];
	sText[0] = '\0';
	if(this->View.bInside)
	{
		snprintf(sText, sizeof(sText), "%d, %d", this->View.iPixelX, this->View.iPixelY);
	}
	this->Status.SetPanelText(this->iPlacePanel, sText);
	snprintf(sText, sizeof(sText), "%d x %d", this->Work.Picture()->Width(), this->Work.Picture()->Height());
	this->Status.SetPanelText(this->iSizePanel, sText);
	snprintf(sText, sizeof(sText), "%d%%", this->View.Percent());
	this->Status.SetPanelText(this->iZoomPanel, sText);
}

void PaintForm::Error(const char *sCaption, const char *sText)
{
	MessageBox::Show(this, sText, sCaption, MB_OK, ICON_ERROR);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files:

bool PaintForm::OnClosing(void)
{
	return this->AskToSave();
}

bool PaintForm::AskToSave(void)
{
	this->View.Stop();
	if(!this->Work.IsModified())
	{
		return true;
	}
	char sText[FILE_MAX_NAME + 48];
	snprintf(sText, sizeof(sText), "Save the changes to %s?", this->FileName());
	switch(MessageBox::Show(this, sText, "Paint", MB_YESNOCANCEL, ICON_QUESTION))
	{
		case DIALOG_YES:	return this->sPath[0] ? this->SaveFile(this->sPath) : this->SaveAs();
		case DIALOG_NO:		return true;
		default:			return false;
	}
}

bool PaintForm::NewPicture(void)
{
	if(!this->Work.New(NEW_WIDTH, NEW_HEIGHT, NEW_COLOR))
	{
		this->Error("New", this->Work.Error());
		return false;
	}
	this->sPath[0] = '\0';
	this->View.Refresh();
	this->View.SetZoom(IMAGEBOX_ACTUAL);
	this->UpdateTitle();
	this->Status.SetText("A new picture.");
	return true;
}

bool PaintForm::LoadFile(const char *sPath)
{
	if(!this->Work.Load(sPath))
	{
		char sText[APPLICATION_MAX_PATH + 96];
		snprintf(sText, sizeof(sText), "%s could not be opened. %s", sPath, this->Work.Error());
		this->Error("Open", sText);
		return false;
	}
	strcpy(this->sPath, sPath);
	this->View.Refresh();
	this->View.SetZoom(IMAGEBOX_ACTUAL);
	this->UpdateTitle();
	this->Status.SetText("");
	return true;
}

bool PaintForm::SaveFile(const char *sPath)
{
	char sText[APPLICATION_MAX_PATH + 96];
	this->View.Stop();
	this->Status.SetText("Saving...");
	Application::Update();
	const char *sError;
	if(!ImageWriter::Save(this->Work.Picture(), sPath, &sError))
	{
		this->Status.SetText("");
		snprintf(sText, sizeof(sText), "%s could not be saved: %s", sPath, sError);
		this->Error("Save", sText);
		return false;
	}
	if(this->sPath != sPath)
	{
		strcpy(this->sPath, sPath);
	}
	this->Work.SetSaved();
	this->UpdateTitle();
	const bool bBMP = strcmpi(sPath + LastIndexOf(sPath, '.'), ".bmp") == 0;
	snprintf(sText, sizeof(sText), "Saved %s.%s", this->FileName(),
		(bBMP && this->Work.HasTransparency()) ? " A BMP file has no transparent parts, they are white in it." : "");
	this->Status.SetText(sText);
	return true;
}

bool PaintForm::SaveAs(void)
{
	SaveFileDialog Dialog;
	char sNew[APPLICATION_MAX_PATH];
	if(this->sPath[0])
	{
		strcpy(sNew, this->sPath);
		sNew[LastIndexOf(sNew, '\\') + 1] = '\0';
		Dialog.SetDirectory(sNew);
	}
	Dialog.SetFileName(this->sPath[0] ? this->FileName() : "Untitled.png");
	if(Dialog.ShowDialog(this) != DIALOG_OK)
	{
		return false;
	}
	strcpy(sNew, Dialog.FileName()); //The dialog asked before replacing a file.
	SYSFILEINFO Info;
	if(LastIndexOf(sNew, '.') <= LastIndexOf(sNew, '\\') && strlen(sNew) + 4 < APPLICATION_MAX_PATH)
	{
		//PNG without an extension. That is another file, so it is asked again.
		strcat(sNew, ".png");
		if(FileSystem::GetFileInfo(sNew, &Info))
		{
			char sText[APPLICATION_MAX_PATH + 48];
			snprintf(sText, sizeof(sText), "%s already exists. Replace it?", sNew);
			if(MessageBox::Show(this, sText, "Save", MB_YESNO, ICON_WARNING) != DIALOG_YES)
			{
				return false;
			}
		}
	}
	return this->SaveFile(sNew);
}

void PaintForm::OnNew(Component *pSender)
{
	if(this->AskToSave())
	{
		this->NewPicture();
	}
}

void PaintForm::OnOpen(Component *pSender)
{
	if(!this->AskToSave())
	{
		return;
	}
	OpenFileDialog Dialog;
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		this->LoadFile(Dialog.FileName());
	}
}

void PaintForm::OnSave(Component *pSender)
{
	if(this->sPath[0])
	{
		this->SaveFile(this->sPath);
	}
	else{
		this->SaveAs();
	}
}

void PaintForm::OnSaveAs(Component *pSender)
{
	this->SaveAs();
}

void PaintForm::OnExit(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Edit and View:

void PaintForm::OnEditOpening(Component *pSender)
{
	this->UndoItem->SetEnabled(this->Work.CanUndo());
	this->RedoItem->SetEnabled(this->Work.CanRedo());
}

void PaintForm::OnUndo(Component *pSender)
{
	this->Work.Undo();
	this->View.Refresh();
	this->OnDrawn(this);
}

void PaintForm::OnRedo(Component *pSender)
{
	this->Work.Redo();
	this->View.Refresh();
	this->OnDrawn(this);
}

void PaintForm::OnSize(Component *pSender)
{
	this->View.Stop();
	int iWidth = this->Work.Picture()->Width();
	int iHeight = this->Work.Picture()->Height();
	SizeForm Size;
	if(!Size.Ask(this, &iWidth, &iHeight))
	{
		return;
	}
	if(!this->Work.Resize(iWidth, iHeight, this->View.uColors[1]))
	{
		this->Error("Picture size", this->Work.Error());
		return;
	}
	this->View.Refresh();
	this->OnDrawn(this);
}

void PaintForm::OnZoomIn(Component *pSender)
{
	this->View.ZoomIn();
}

void PaintForm::OnZoomOut(Component *pSender)
{
	this->View.ZoomOut();
}

void PaintForm::OnActual(Component *pSender)
{
	this->View.SetZoom(IMAGEBOX_ACTUAL);
}

void PaintForm::OnKeys(Component *pSender)
{
	MessageBox::Show(this, sKeysText, "Keys", MB_OK, ICON_INFORMATION);
}

void PaintForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The tools and the picture:

void PaintForm::OnToolsOpening(Component *pSender)
{
	for(uint uTool = 0; uTool < TOOL_COUNT; uTool++)
	{
		this->ToolItems[uTool]->SetChecked(uTool == this->Tools.Selected());
	}
}

void PaintForm::OnToolItem(Component *pSender)
{
	for(uint uTool = 0; uTool < TOOL_COUNT; uTool++)
	{
		if(this->ToolItems[uTool] == pSender)
		{
			this->Tools.Select(uTool);
			this->OnToolChanged(pSender);
		}
	}
}

void PaintForm::OnToolChanged(Component *pSender)
{
	this->View.Stop();
	this->View.uTool = this->Tools.Selected();
}

void PaintForm::OnWidthChanged(Component *pSender)
{
	this->View.iLineWidth = this->Widths.LineWidth();
}

void PaintForm::OnColorsChanged(Component *pSender)
{
	this->View.uColors[0] = this->Colors.Color(0);
	this->View.uColors[1] = this->Colors.Color(1);
}

void PaintForm::OnPicked(Component *pSender)
{
	this->Colors.SetColors(this->View.uColors[0], this->View.uColors[1]);
}

void PaintForm::OnDrawn(Component *pSender)
{
	this->UpdateTitle();
	this->UpdateStatus();
}

void PaintForm::OnMoved(Component *pSender)
{
	this->UpdateStatus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
