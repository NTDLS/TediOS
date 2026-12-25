////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _COMMANDS_CPP_
#define _COMMANDS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The menus of Edit and what they do: files, the clipboard, searching and help. See Editor.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "Editor.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WRITE_BUFFER_SIZE	32768
#define MAX_MENU_ITEMS		12

typedef struct _tag_Menu_Item {
	const char *sText;			//See Dialogs::Menu().
	EDITCOMMAND Command;
} MENUITEM;

const char *gMenuTitles[MENU_COUNT] = { "File", "Edit", "Search", "View", "Help" };

static const MENUITEM gFileMenu[] = {
	{ "New\tCtrl+N", CMD_NEW },
	{ "Open...\tCtrl+O", CMD_OPEN },
	{ "Save\tCtrl+S", CMD_SAVE },
	{ "Save as...", CMD_SAVEAS },
	{ "-", CMD_NONE },
	{ "Exit\tAlt+X", CMD_EXIT }
};

static const MENUITEM gEditMenu[] = {
	{ "Undo\tCtrl+Z", CMD_UNDO },
	{ "Redo\tCtrl+Y", CMD_REDO },
	{ "-", CMD_NONE },
	{ "Cut\tCtrl+X", CMD_CUT },
	{ "Copy\tCtrl+C", CMD_COPY },
	{ "Paste\tCtrl+V", CMD_PASTE },
	{ "Delete\tDel", CMD_DELETE },
	{ "-", CMD_NONE },
	{ "Select all\tCtrl+A", CMD_SELECTALL }
};

static const MENUITEM gSearchMenu[] = {
	{ "Find...\tCtrl+F", CMD_FIND },
	{ "Next\tF3", CMD_FINDNEXT },
	{ "Replace...\tCtrl+H", CMD_REPLACE },
	{ "-", CMD_NONE },
	{ "Go to line...\tCtrl+G", CMD_GOTO }
};

//The texts of View change with the settings, see OpenMenu().
static const MENUITEM gViewMenu[] = {
	{ "", CMD_LINENUMBERS },
	{ "", CMD_OVERWRITE }
};

static const MENUITEM gHelpMenu[] = {
	{ "Keys\tF1", CMD_KEYS },
	{ "-", CMD_NONE },
	{ "About " TOS_APP_NAME, CMD_ABOUT }
};

static const MENUITEM *gMenus[MENU_COUNT] = { gFileMenu, gEditMenu, gSearchMenu, gViewMenu, gHelpMenu };
static const int gMenuSizes[MENU_COUNT] = {
	sizeof(gFileMenu) / sizeof(MENUITEM), sizeof(gEditMenu) / sizeof(MENUITEM), sizeof(gSearchMenu) / sizeof(MENUITEM),
	sizeof(gViewMenu) / sizeof(MENUITEM), sizeof(gHelpMenu) / sizeof(MENUITEM)
};

static const char *sKeysText =
	"Arrows, Home, End, PgUp and PgDn move, Ctrl+Left and Ctrl+Right by words, Ctrl+Home and Ctrl+End to the ends."
	" Hold Shift to select.\n"
	"\n"
	"Ctrl+X, Ctrl+C and Ctrl+V cut, copy and paste. Shift+Del, Ctrl+Ins and Shift+Ins do it too.\n"
	"Ctrl+Z undoes, Ctrl+Y redoes.\n"
	"Tab and Shift+Tab indent the selected lines.\n"
	"Ins switches between inserting and overwriting.\n"
	"\n"
	"Ctrl+F finds, F3 finds the next, Ctrl+H replaces, Ctrl+G goes to a line.\n"
	"Ctrl+N, Ctrl+O and Ctrl+S: new, open and save. Alt+X exits.\n"
	"\n"
	"Alt and the underlined letter opens a menu, so does F10. The mouse selects, a double-click selects a word,"
	" and a click on a line number selects the line.";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::ShowAbout(void)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	this->UI.Message(sVerTitle, sVerBlurb);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::OpenMenu(int iMenu)
{
	while(iMenu >= 0)
	{
		this->iOpenMenu = iMenu;
		this->Draw();

		const char *sItems[MAX_MENU_ITEMS];
		bool bEnabled[MAX_MENU_ITEMS];
		const int iCount = gMenuSizes[iMenu];
		for(int iItem = 0; iItem < iCount; iItem++)
		{
			const EDITCOMMAND Command = gMenus[iMenu][iItem].Command;
			sItems[iItem] = gMenus[iMenu][iItem].sText;
			switch(Command)
			{
				case CMD_UNDO:			bEnabled[iItem] = this->Doc.CanUndo(); break;
				case CMD_REDO:			bEnabled[iItem] = this->Doc.CanRedo(); break;
				case CMD_CUT:
				case CMD_COPY:			bEnabled[iItem] = this->HasSelection(); break;
				case CMD_PASTE:			bEnabled[iItem] = Clipboard::HasText(); break;
				case CMD_FINDNEXT:		bEnabled[iItem] = this->sFind[0] != '\0'; break;
				case CMD_LINENUMBERS:
					sItems[iItem] = this->bLineNumbers ? "Hide line numbers\tCtrl+L" : "Display line numbers\tCtrl+L";
					bEnabled[iItem] = true;
					break;
				case CMD_OVERWRITE:
					sItems[iItem] = this->bOverwrite ? "Insert mode\tIns" : "Overwrite mode\tIns";
					bEnabled[iItem] = true;
					break;
				default:				bEnabled[iItem] = true; break;
			}
		}

		const int iChoice = this->UI.Menu(this->MenuTitleX(iMenu), MENUBAR_HEIGHT, sItems, bEnabled, iCount);
		this->bDirty = true;
		switch(iChoice)
		{
			case MENU_PREVIOUS:
				iMenu = (iMenu + MENU_COUNT - 1) % MENU_COUNT;
				break;
			case MENU_NEXT:
				iMenu = (iMenu + 1) % MENU_COUNT;
				break;
			case MENU_OUTSIDE:
			{
				//A click on another title opens that menu.
				const int iOther = (this->UI.LastEvent.iY < MENUBAR_HEIGHT) ? this->MenuAt(this->UI.LastEvent.iX) : -1;
				iMenu = (iOther != iMenu) ? iOther : -1;
				break;
			}
			case MENU_CANCEL:
				iMenu = -1;
				break;
			default:
				this->iOpenMenu = -1;
				this->Execute(gMenus[iMenu][iChoice].Command);
				return;
		}
	}
	this->iOpenMenu = -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::ShowContextMenu(int iX, int iY)
{
	static const char *sItems[] = { "Cut\tCtrl+X", "Copy\tCtrl+C", "Paste\tCtrl+V", "-", "Select all\tCtrl+A" };
	static const EDITCOMMAND Commands[] = { CMD_CUT, CMD_COPY, CMD_PASTE, CMD_NONE, CMD_SELECTALL };
	const bool bEnabled[] = { this->HasSelection(), this->HasSelection(), Clipboard::HasText(), true, true };

	const int iChoice = this->UI.Menu(iX, iY, sItems, bEnabled, 5);
	this->bDirty = true;
	if(iChoice >= 0)
	{
		this->Execute(Commands[iChoice]);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::Execute(EDITCOMMAND Command)
{
	TEXTPOS Pos;
	this->bDirty = true;

	switch(Command)
	{
		case CMD_NEW:
			if(this->AskToSave())
			{
				this->Doc.SetText("", 0);
				this->sPath[0] = '\0';
				this->iTopLine = 0;
				this->iLeftColumn = 0;
				Pos.iLine = 0;
				Pos.iColumn = 0;
				this->MoveCursor(Pos, false);
			}
			break;
		case CMD_OPEN:
			if(this->AskToSave())
			{
				char sName[UI_MAX_TEXT] = "";
				char sFull[APPLICATION_MAX_PATH];
				if(this->UI.InputText("Open", "The file to open:", sName, sizeof(sName)))
				{
					if(FullPath(sName, sFull))
					{
						this->LoadFile(sFull, false);
					}
					else{
						this->UI.Message("Open", "The path is too long.");
					}
				}
			}
			break;
		case CMD_SAVE:
			if(this->sPath[0])
			{
				this->SaveFile(this->sPath);
			}
			else{
				this->SaveAs();
			}
			break;
		case CMD_SAVEAS:
			this->SaveAs();
			break;
		case CMD_EXIT:
			this->bExit = this->AskToSave();
			break;

		case CMD_UNDO:
			if(this->Doc.Undo(&Pos))
			{
				this->MoveCursor(Pos, false);
			}
			break;
		case CMD_REDO:
			if(this->Doc.Redo(&Pos))
			{
				this->MoveCursor(Pos, false);
			}
			break;
		case CMD_CUT:
			if(this->HasSelection())
			{
				this->Copy();
				this->Doc.BeginGroup();
				this->DeleteSelection();
			}
			break;
		case CMD_COPY:
			this->Copy();
			break;
		case CMD_PASTE:
			this->Paste();
			break;
		case CMD_DELETE:
			this->DeleteForward();
			break;
		case CMD_SELECTALL:
			Pos.iLine = this->Doc.LineCount() - 1;
			Pos.iColumn = this->Doc.LineLength(Pos.iLine);
			this->Anchor.iLine = 0;
			this->Anchor.iColumn = 0;
			this->Cursor = Pos;
			this->LastEdit = EDIT_OTHER;
			break;

		case CMD_FIND:
			this->Find(true);
			break;
		case CMD_FINDNEXT:
			this->Find(this->sFind[0] == '\0');
			break;
		case CMD_REPLACE:
			this->Replace();
			break;
		case CMD_GOTO:
			this->GoToLine();
			break;

		case CMD_LINENUMBERS:
			this->bLineNumbers = !this->bLineNumbers;
			this->ScrollToCursor();
			break;
		case CMD_OVERWRITE:
			this->bOverwrite = !this->bOverwrite;
			break;

		case CMD_KEYS:
			this->UI.Message("Keys", sKeysText);
			break;
		case CMD_ABOUT:
			this->ShowAbout();
			break;

		default:
			break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files:

//Paths are the same with upper or lower case.
static bool SamePath(const char *sA, const char *sB)
{
	while(*sA && ToUpper(*sA) == ToUpper(*sB))
	{
		sA++;
		sB++;
	}
	return ToUpper(*sA) == ToUpper(*sB);
}

const char *Editor::FileName(void)
{
	if(this->sPath[0] == '\0')
	{
		return "Untitled";
	}
	const char *sName = this->sPath;
	for(const char *sPos = this->sPath; *sPos; sPos++)
	{
		if(*sPos == '\\')
		{
			sName = sPos + 1;
		}
	}
	return sName;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::SetStatus(const char *sText)
{
	strncpy(this->sStatus, sText, sizeof(this->sStatus) - 1);
	this->sStatus[sizeof(this->sStatus) - 1] = '\0';
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Editor::AskToSave(void)
{
	if(!this->Doc.IsModified())
	{
		return true;
	}

	static const char *sButtons[] = { "Save", "Don't save", "Cancel" };
	char sText[FILE_MAX_NAME + 48];
	snprintf(sText, sizeof(sText), "Save the changes to %s?", this->FileName());

	this->bDirty = true;
	switch(this->UI.Ask("Edit", sText, sButtons, 3))
	{
		case 0:		return this->sPath[0] ? this->SaveFile(this->sPath) : this->SaveAs();
		case 1:		return true;
		default:	return false;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Editor::LoadFile(const char *sPath, bool bNewIfMissing)
{
	char sText[APPLICATION_MAX_PATH + 96];
	SYSFILEINFO Info;
	this->bDirty = true;

	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		if(bNewIfMissing)
		{
			//Like the old Edit: a name that does not exist yet is a new file, saved there.
			this->Doc.SetText("", 0);
			strcpy(this->sPath, sPath);
			this->SetStatus("A new file.");
			return true;
		}
		snprintf(sText, sizeof(sText), "%s could not be opened: %s.", sPath, FileSystem::LastErrorText());
		this->UI.Message("Open", sText);
		return false;
	}
	if(Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		snprintf(sText, sizeof(sText), "%s is a directory.", sPath);
		this->UI.Message("Open", sText);
		return false;
	}
	if(Info.uSize > MAX_FILE_SIZE)
	{
		snprintf(sText, sizeof(sText), "%s is too large, Edit opens files up to %d MB.", sPath, MAX_FILE_SIZE / (1024 * 1024));
		this->UI.Message("Open", sText);
		return false;
	}

	char *pBuffer = (char *)malloc(Info.uSize + 1);
	File Input;
	uint uRead = 0;
	if(pBuffer && Input.Open(sPath, FILE_READ))
	{
		while(uRead < Info.uSize)
		{
			const uint uBytes = Input.Read(pBuffer + uRead, (uint)(Info.uSize - uRead));
			if(uBytes == 0 || uBytes == FILE_ERROR)
			{
				break;
			}
			uRead += uBytes;
		}
		Input.Close();
	}

	bool bOK = false;
	if(!pBuffer)
	{
		this->UI.Message("Open", "There is not enough memory for this file.");
	}
	else if(uRead != Info.uSize)
	{
		snprintf(sText, sizeof(sText), "%s could not be read: %s.", sPath, FileSystem::LastErrorText());
		this->UI.Message("Open", sText);
	}
	else if(!this->Doc.SetText(pBuffer, (int)Info.uSize))
	{
		this->Doc.SetText("", 0);
		this->sPath[0] = '\0';
		this->UI.Message("Open", "There is not enough memory for this file.");
	}
	else{
		strcpy(this->sPath, sPath);
		bOK = true;
	}

	if(pBuffer)
	{
		free(pBuffer);
	}

	TEXTPOS Start;
	Start.iLine = 0;
	Start.iColumn = 0;
	this->iTopLine = 0;
	this->iLeftColumn = 0;
	this->MoveCursor(Start, false);
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Writes all lines, with the line breaks that the file had.
bool Editor::SaveFile(const char *sPath)
{
	char sText[APPLICATION_MAX_PATH + 96];
	this->bDirty = true;

	char *pBuffer = (char *)malloc(WRITE_BUFFER_SIZE);
	if(!pBuffer)
	{
		this->UI.Message("Save", "There is not enough memory to save.");
		return false;
	}

	File Output(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	if(!Output.IsOpen())
	{
		free(pBuffer);
		snprintf(sText, sizeof(sText), "%s could not be saved: %s.", sPath, FileSystem::LastErrorText());
		this->UI.Message("Save", sText);
		return false;
	}

	const char *sBreak = this->Doc.UsesCRLF() ? "\r\n" : "\n";
	const int iBreak = strlen(sBreak);
	bool bOK = true;
	uint uTotal = 0;
	int iUsed = 0;

	for(int iLine = 0; iLine < this->Doc.LineCount() && bOK; iLine++)
	{
		//Each line, and then its line break, in parts that fit the buffer.
		for(int iPart = 0; iPart < 2 && bOK; iPart++)
		{
			const char *pText = (iPart == 0) ? this->Doc.LineText(iLine) : sBreak;
			int iLength = (iPart == 0) ? this->Doc.LineLength(iLine) : (iLine < this->Doc.LineCount() - 1) ? iBreak : 0;
			while(iLength > 0 && bOK)
			{
				const int iCopy = (iLength < WRITE_BUFFER_SIZE - iUsed) ? iLength : WRITE_BUFFER_SIZE - iUsed;
				memcpy(pBuffer + iUsed, pText, iCopy);
				iUsed += iCopy;
				pText += iCopy;
				iLength -= iCopy;
				if(iUsed == WRITE_BUFFER_SIZE)
				{
					bOK = Output.Write(pBuffer, iUsed) == (uint)iUsed;
					uTotal += iUsed;
					iUsed = 0;
				}
			}
		}
	}
	if(bOK && iUsed > 0)
	{
		bOK = Output.Write(pBuffer, iUsed) == (uint)iUsed;
		uTotal += iUsed;
	}

	Output.Close();
	free(pBuffer);

	if(!bOK)
	{
		snprintf(sText, sizeof(sText), "%s could not be saved completely: %s.", sPath, FileSystem::LastErrorText());
		this->UI.Message("Save", sText);
		return false;
	}

	if(this->sPath != sPath)
	{
		strcpy(this->sPath, sPath);
	}
	this->Doc.SetSaved();
	snprintf(sText, sizeof(sText), "Saved %s, %u bytes.", this->FileName(), uTotal);
	this->SetStatus(sText);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Editor::SaveAs(void)
{
	char sName[UI_MAX_TEXT];
	char sFull[APPLICATION_MAX_PATH];
	strcpy(sName, this->sPath);

	this->bDirty = true;
	if(!this->UI.InputText("Save as", "Save the file as:", sName, sizeof(sName)))
	{
		return false;
	}
	if(!FullPath(sName, sFull))
	{
		this->UI.Message("Save as", "The path is too long.");
		return false;
	}

	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sFull, &Info))
	{
		char sText[APPLICATION_MAX_PATH + 64];
		if(Info.uAttributes & FILEATTRIB_DIRECTORY)
		{
			snprintf(sText, sizeof(sText), "%s is a directory.", sFull);
			this->UI.Message("Save as", sText);
			return false;
		}
		if(!SamePath(sFull, this->sPath))
		{
			snprintf(sText, sizeof(sText), "%s already exists. Replace it?", sFull);
			if(!this->UI.Confirm("Save as", sText))
			{
				return false;
			}
		}
	}

	return this->SaveFile(sFull);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The clipboard, which all applications share.

void Editor::Copy(void)
{
	if(!this->HasSelection())
	{
		return;
	}

	TEXTPOS Start;
	TEXTPOS End;
	int iLength;
	this->GetSelection(&Start, &End);
	char *pText = this->Doc.GetText(Start, End, &iLength);
	if(!pText)
	{
		this->OutOfMemory();
		return;
	}

	if(!Clipboard::SetText(pText, iLength))
	{
		this->OutOfMemory();
	}
	free(pText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::Paste(void)
{
	uint uLength;
	char *pText = Clipboard::GetText(&uLength);
	if(!pText)
	{
		return;
	}

	this->Doc.BeginGroup();
	if(!this->DeleteSelection())
	{
		free(pText);
		return;
	}

	TEXTPOS End;
	const bool bInserted = this->Doc.Insert(this->Cursor, pText, uLength, &End);
	free(pText);
	if(!bInserted)
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(End, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Searching:

void Editor::Find(bool bAsk)
{
	this->bDirty = true;
	if(bAsk && !this->UI.InputText("Find", "Find what:", this->sFind, sizeof(this->sFind), true))
	{
		return;
	}
	if(this->sFind[0] == '\0')
	{
		return;
	}

	//From the end of the selection, so that the next search does not find the same text.
	TEXTPOS Start;
	TEXTPOS End;
	bool bWrapped;
	this->GetSelection(&Start, &End);
	if(!this->Doc.Find(this->sFind, End, &Start, &End, &bWrapped))
	{
		char sText[UI_MAX_TEXT + 32];
		snprintf(sText, sizeof(sText), "\"%s\" was not found.", this->sFind);
		this->UI.Message("Find", sText);
		return;
	}

	this->MoveCursor(Start, false);
	this->MoveCursor(End, true);
	if(bWrapped)
	{
		this->SetStatus("Found it after starting again at the top.");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Goes through the whole text from the top, and asks for each one until All is chosen. It is all one step to undo.
void Editor::Replace(void)
{
	static const char *sButtons[] = { "Yes", "No", "All", "Cancel" };

	this->bDirty = true;
	if(!this->UI.InputText("Replace", "Find what:", this->sFind, sizeof(this->sFind), true) || this->sFind[0] == '\0'
		|| !this->UI.InputText("Replace", "Replace it with:", this->sReplace, sizeof(this->sReplace), true))
	{
		return;
	}

	const int iReplace = strlen(this->sReplace);
	TEXTPOS From;
	From.iLine = 0;
	From.iColumn = 0;
	bool bAll = false;
	int iCount = 0;
	this->Doc.BeginGroup();

	while(true)
	{
		TEXTPOS Start;
		TEXTPOS End;
		bool bWrapped;
		if(!this->Doc.Find(this->sFind, From, &Start, &End, &bWrapped) || bWrapped)
		{
			break;
		}

		if(!bAll)
		{
			//Displayed near the top, so that the question does not cover it.
			this->MoveCursor(Start, false);
			this->MoveCursor(End, true);
			this->ScrollTo(Start.iLine - 3, this->iLeftColumn);
			this->Draw();
			const int iAnswer = this->UI.Ask("Replace", "Replace this one?", sButtons, 4);
			if(iAnswer == 1)
			{
				From = End;
				continue;
			}
			if(iAnswer != 0 && iAnswer != 2)
			{
				break;
			}
			bAll = (iAnswer == 2);
		}

		TEXTPOS After;
		if(!this->Doc.Delete(Start, End) || !this->Doc.Insert(Start, this->sReplace, iReplace, &After))
		{
			this->OutOfMemory();
			break;
		}
		From = After;
		iCount++;
	}

	this->MoveCursor(From, false);
	char sText[64];
	snprintf(sText, sizeof(sText), (iCount == 1) ? "Replaced %d time." : "Replaced %d times.", iCount);
	this->SetStatus(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::GoToLine(void)
{
	char sText[64];
	char sPrompt[64];
	snprintf(sText, sizeof(sText), "%d", this->Cursor.iLine + 1);
	snprintf(sPrompt, sizeof(sPrompt), "Line number, 1 to %d:", this->Doc.LineCount());

	this->bDirty = true;
	if(!this->UI.InputText("Go to line", sPrompt, sText, sizeof(sText)))
	{
		return;
	}

	TEXTPOS Pos;
	Pos.iLine = atoi(sText) - 1;
	Pos.iColumn = 0;
	this->MoveCursor(Pos, false);
	this->ScrollTo(this->Cursor.iLine - this->iRows / 2, 0); //In the middle, where it is easy to find.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
