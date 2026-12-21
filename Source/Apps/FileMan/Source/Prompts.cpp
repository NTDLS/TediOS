////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILEMAN_PROMPTS_CPP_
#define _FILEMAN_PROMPTS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    File Manager's side of the dialogs in "Common/UI/Dialogs.h": the main window has to be drawn again after each of them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

#include "FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *ActionText(FILEMANAGERACTION Action)
{
	switch(Action)
	{
		case ACTION_OPEN:		return "Open";
		case ACTION_UP:			return "Up";
		case ACTION_NEWDIRECTORY:	return "New directory";
		case ACTION_RENAME:		return "Rename\tF2";
		case ACTION_DELETE:		return "Delete\tDel";
		case ACTION_COPY:		return "Copy\tCtrl+C";
		case ACTION_CUT:		return "Cut\tCtrl+X";
		case ACTION_PASTE:		return "Paste\tCtrl+V";
		case ACTION_REFRESH:	return "Refresh\tF5";
		case ACTION_EXIT:		return "Exit";
		case ACTION_COPYHERE:	return "Copy here";
		case ACTION_MOVEHERE:	return "Move here";
		default:				return "";
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int FileManager::Ask(const char *sTitle, const char *sText, const char **sButtons, int iButtons)
{
	this->bDirty = true;
	return this->UI.Ask(sTitle, sText, sButtons, iButtons);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Message(const char *sTitle, const char *sText)
{
	this->bDirty = true;
	this->UI.Message(sTitle, sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::Confirm(const char *sTitle, const char *sText)
{
	this->bDirty = true;
	return this->UI.Confirm(sTitle, sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::InputText(const char *sTitle, const char *sPrompt, char *sInOut, int iMaxSize)
{
	this->bDirty = true;
	return this->UI.InputText(sTitle, sPrompt, sInOut, iMaxSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::ShowProgress(const char *sTitle, const char *sText, ui64 uDone, ui64 uTotal)
{
	this->bDirty = true;
	this->UI.ShowProgress(sTitle, sText, uDone, uTotal);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::Cancelled(void)
{
	return this->UI.Cancelled();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A menu at the pointer. Returns ACTION_NONE if the user clicked elsewhere or pressed Esc.
FILEMANAGERACTION FileManager::ContextMenu(int iX, int iY, const FILEMANAGERACTION *pActions, int iCount)
{
	const char *sItems[16];
	iCount = (iCount > 16) ? 16 : iCount;
	for(int iAction = 0; iAction < iCount; iAction++)
	{
		sItems[iAction] = ActionText(pActions[iAction]);
	}

	this->bDirty = true;
	const int iChoice = this->UI.Menu(iX, iY, sItems, NULL, iCount);
	return (iChoice >= 0) ? pActions[iChoice] : ACTION_NONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
