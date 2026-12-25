////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_APP_H_
#define _DESKTOP_APP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktop: the desktop, with icons and a taskbar. The taskbar displays the forms of the applications that Desktop started,
        and those that they started, like from the command line of Cmd. The round button at its left, Task,
        opens a menu with the shortcuts of AppData\Desktop\Menu, "Run..." to start an application by its name,
        "Preferences..." for the settings of the user, and "End Session" to exit, restart or shut down. CTRL+C does not end it.
        See Documentation/Guide/Desktop.md.

    Background  The whole screen above the taskbar, below every other form, with the icons of
                AppData\Desktop\Contents: an IconView.
    IconView    The icons: a double click opens one, the right button displays the menu for files that Explore has too, and they can be
                dragged to another place of the grid, which is kept in AppData\Desktop\Layout.yaml, or to and from other forms.
    Taskbar     The shortcuts of AppData\Desktop\Taskbar are icons beside the clock.
                Always on top, and a click on it leaves the keys with the active form: a click on the button of a
                form activates it, minimizes it when it is active, and displays it again when it is minimized.
    VolumeButton  The loudspeaker beside the clock: a click opens VolumeForm, and the wheel changes the volume. See Volume.cpp.
    RunForm     Asks for the name of an application, and starts it.
    EndSessionForm  Exits Desktop, or restarts or shuts down the system, after a question. See EndSession.cpp.
    PreferencesForm  The settings of the user, see PreferencesForm.h.
    Shortcut.cpp  The files that Desktop displays, and its settings. Shortcuts (*.lnk) are in the FileTools library.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Imaging/Icons.h"
#include "../../../Common/FileTools/FileCommands.h"
#include "../../../Common/FileTools/Shortcut.h"
#include "PreferencesForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TASKBAR_HEIGHT		34
#define MAX_PROCESSES		32		//Started by Desktop and still running.
#define MAX_TASK_BUTTONS	32
#define MAX_MENU_DEPTH		8		//Directories in directories of Menu.
#define MAX_SHORTCUTS		16		//Beside the clock.

#define DESKTOP_CONTENTS	"Contents"
#define DESKTOP_MENU		"Menu"
#define DESKTOP_TASKBAR		"Taskbar"
#define DESKTOP_LAYOUT		"Layout.yaml"
#define DESKTOP_SETTINGS	"Settings.yaml"

class Taskbar;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Shortcut.cpp
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ENTRY_SHORTCUT		0
#define ENTRY_DIRECTORY		1
#define ENTRY_APPLICATION	2	//A .bxe
#define ENTRY_FILE			3	//Anything else: System\Associations.yaml says what opens it.

//A file or a directory of Contents, Menu or Taskbar, as Desktop displays it.
struct DesktopEntry {
	char sPath[APPLICATION_MAX_PATH];
	char sFile[FILE_MAX_NAME];		//The name of the file, which Layout.yaml uses.
	char sLabel[FILE_MAX_NAME];		//What is displayed.
	uint uKind;						//ENTRY_*
	const Image *pIcon;				//NULL if there is none.
	Image *pOwnIcon;				//A PNG file that a shortcut names, freed with the entry.
	int iColumn;					//The place on the desktop, -1 when it has none yet.
	int iRow;
};

namespace DesktopFiles {
	//A directory of AppData\Desktop, like "C:\AppData\Desktop\Menu": next to the directory of Desktop, or on C:.
	//sSub NULL for AppData\Desktop itself.
	void Directory(const char *sSub, char *sOut);

	//The color of the desktop in Settings.yaml, COLOR_DESKTOP if there is none.
	uint Color(void);
	//Writes it there, like SaveResolution().
	bool SaveColor(uint uColor);
	//Its size in Settings.yaml. DESKTOP_WIDTH and DESKTOP_HEIGHT if there is none, or if it can not be read.
	void Resolution(uint *pWidth, uint *pHeight);
	//Writes it there. The rest of the file stays as it is. False with FileSystem::LastErrorText() when it failed.
	bool SaveResolution(uint uWidth, uint uHeight);

	//The volume in Settings.yaml. What it does not say stays as it is.
	void Volume(uint *pVolume, bool *pMuted);
	bool SaveVolume(uint uVolume, bool bMuted);

	//The files and directories in sDirectory, directories first, each in the order of its label. Icons of iIconSize pixels.
	//With bExtensions, the label of a shortcut is the whole name of its file. NULL and 0 when there are none. FreeEntries() frees them.
	DesktopEntry *ReadEntries(const char *sDirectory, int iIconSize, uint *pCount, bool bExtensions = false);
	void FreeEntries(DesktopEntry *pEntries, uint uCount);
	//Changes when the files in a directory of AppData\Desktop change, and with bSubDirectories those in its directories. To see that
	//without reading all of them again.
	uint Signature(const char *sSub, bool bSubDirectories = false);

	//Opens it like FileOpener::Open(). An application that starts gets a button on the taskbar.
	bool Open(const DesktopEntry *pEntry, Form *pOwner, Taskbar *pTaskbar);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RunForm : public Form {
public:
	RunForm(Taskbar *pTaskbar);
	void Open(void);			//Empty, in the middle of the screen.

private:
	void OnOk(Component *pSender);
	void OnCancel(Component *pSender);

	Taskbar *pTaskbar;
	Label Prompt;
	TextBox Command;
	Label Error;
	Button Ok;
	Button Cancel;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class EndSessionForm : public Form {
public:
	EndSessionForm(void);
	void Open(void);			//In the middle of the screen.

protected:
	virtual void OnFontChanged(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void AddButton(Button *pButton, const char *sText, const char *sIcon);
	void PlaceButtons(void);
	bool Confirm(const char *sQuestion, const char *sCaption);
	void OnExit(Component *pSender);
	void OnRestart(Component *pSender);
	void OnShutDown(Component *pSender);

	Button Exit;
	Button Restart;
	Button ShutDown;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A button of the taskbar that is an icon without a frame: Task, and the shortcuts. With its text if there is no icon.
class IconButton : public Button {
public:
	IconButton(void);
	bool IsHeld(void) { return this->IsPressed(); }	//In the middle of a click.
	EventHandler Press;					//When the button of the mouse goes down. Click comes when it is released.
	void SetIcon(const Image *pIcon);	//It does not own the icon. Another size is made TASKBAR_ICON_SIZE.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	void PaintBack(Painter *pPainter);

private:
	const Image *pIcon;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Opens above the taskbar, and closes when another form is activated.
class VolumeForm : public Form {
public:
	VolumeForm(void);
	void Open(int iRight, int iBottom);
	void Update(void);

	EventHandler Changed;		//The volume, by the user.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void OnLevel(Component *pSender);
	void OnMute(Component *pSender);
	void OnDeactivated(Component *pSender);

	Slider Level;
	Label Percent;
	CheckBox Mute;
};

//The volume of the system. It is kept in AppData\Desktop\Settings.yaml.
class VolumeButton : public IconButton {
public:
	VolumeButton(void);
	void Restore(void);
	bool Update(void);			//True if it has changed since the last time.
	void Check(void);			//Every second: another application can change it. Saves it when it has changed.
	void Save(void);

	EventHandler Changed;		//By the wheel.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);

private:
	uint uVolume;
	bool bMuted;
	uint uSavedVolume;
	bool bSavedMuted;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The button of one form on the taskbar.
class TaskButton : public Button {
public:
	TaskButton(void);
	void Update(const SYSFORMINFO *pInfo);
	int NeededWidth(void);	//For the whole title.

	uint uForm;
	uint uState;
	bool bActive;		//The form has the keys.

protected:
	virtual void OnPaint(Painter *pPainter);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Taskbar : public Form {
public:
	Taskbar(void);
	virtual ~Taskbar(void);

	void OpenPreferences(void);
	EventHandler SettingsSaved;		//By the form of the preferences: AppData\Desktop\Settings.yaml may have changed.
	void Started(uint uProcessId);	//An application that Desktop started: its forms get buttons.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnDesktopChanged(uint uForm);
	virtual void OnMenuKey(void);	//The Windows key opens the menu, or closes it.
	virtual void OnScreenSize(void);
	virtual void OnFontChanged(void);

private:
	void Refresh(void);				//The buttons, from the forms on the desktop.
	void PlaceButtons(void);

	void SetButtonCount(uint uCount);
	bool IsStarted(uint uProcessId);
	void UpdateClock(void);
	void PlaceRight(void);			//The clock, and the loudspeaker and the shortcuts at its left.

	//The shortcuts of AppData\Desktop\Taskbar.
	void LoadShortcuts(void);
	void FreeShortcuts(void);
	void CheckShortcuts(void);		//Loads them again when the directory has changed.
	void OnShortcut(Component *pSender);

	//The menu, from AppData\Desktop\Menu. Reading that takes a while, so it is done before the menu is needed, and again when the
	//files have changed.
	void BuildMenu(void);
	void OnCheckMenu(Component *pSender);
	void AddDirectory(ContextMenu *pMenu, const char *sDirectory, uint uDepth);
	void FreeMenuEntries(void);

	void OpenMenu(bool bSelectFirst);
	void OnTask(Component *pSender);
	void OnMenuEntry(Component *pSender);
	void OnRun(Component *pSender);
	void OnPreferences(Component *pSender);
	void OnSettingsSaved(Component *pSender);
	void OnAbout(Component *pSender);
	void OnEndSession(Component *pSender);
	void OnFormButton(Component *pSender);
	void OnTick(Component *pSender);
	void OnVolume(Component *pSender);
	void OnVolumeChanged(Component *pSender);

	IconButton Task;
	ContextMenu Menu;
	VolumeButton Speaker;
	VolumeForm Volume;
	Label Clock;
	int iClockWidth;
	Timer Ticker;
	RunForm Run;
	EndSessionForm EndSession;
	PreferencesForm Prefs;

	TaskButton *pButtons[MAX_TASK_BUTTONS];
	uint uButtonCount;
	IconButton *pShortcuts[MAX_SHORTCUTS];	//Each has its entry as its Tag().
	uint uShortcutCount;
	DesktopEntry *pShortcutEntries;
	uint uShortcutEntries;
	uint uShortcutSignature;
	bool bOpening;							//One of them or of the menu, which can display a message: they have to stay.
	uint uProcesses[MAX_PROCESSES];
	uint uProcessCount;

	//The entries that the items of the menu point to, a block for each directory.
	struct MenuBlock {
		DesktopEntry *pEntries;
		uint uCount;
		MenuBlock *pNext;
	};
	MenuBlock *pMenuBlocks;
	uint uMenuSignature;
	Timer MenuChecker;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The icons of the desktop, on a grid of cells. Drawn on the color of the desktop.
class IconView : public Control, private FileView {
public:
	IconView(Taskbar *pTaskbar);
	virtual ~IconView(void);

	//From Contents and Layout.yaml. An icon without a place gets one, which bSave writes to Layout.yaml.
	void Reload(bool bSave = true);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnDoubleClick(void);
	virtual void OnDragOver(int iX, int iY);
	virtual void OnDragLeave(void);
	virtual ContextMenu *ClickMenu(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	//For FileCommands:
	virtual Form *OwnerForm(void) { return this->FindForm(); }
	virtual void SelectedFiles(PathList *pOut);
	virtual void CurrentDirectory(char *sOut);
	virtual void OpenSelected(void);
	virtual void FileMoved(const char *sFrom, const char *sTo);
	virtual void FilesChanged(const char *sSelect);
	virtual void ProcessStarted(uint uId);
	virtual bool CanArrange(void) { return true; }
	virtual void Arrange(const char *const *sPaths, uint uCount);

	int Columns(void);
	int Rows(void);
	Rect CellRect(int iColumn, int iRow);
	int EntryAt(int iX, int iY);				//-1 if there is none.
	int EntryInCell(int iColumn, int iRow);		//-1 if the cell is free.
	int EntryOf(const char *sFile);				//-1 if there is none.
	bool IsOwnDrag(void);						//One of its icons is dragged, to any form.
	void DropCell(int iX, int iY, int *pColumn, int *pRow);	//Where something goes that is dropped there.
	bool DropDirectory(char *sOut);				//The directory that a drop goes into. False if it is the one of the desktop.
	void Place(void);							//Gives the entries without a place the first free cells.
	void LoadLayout(void);
	bool SaveLayout(void);
	void CheckSettings(void);					//Reads Settings.yaml if it has changed.
	void DrawEntry(Painter *pPainter, const DesktopEntry *pEntry, int iX, int iY, bool bSelected, uint uOpacity);
	void OnCheck(Component *pSender);
	void OnRefresh(Component *pSender);
	void OnIconDrag(Component *pSender);
	void OnIconOver(Component *pSender);
	void OnIconDrop(Component *pSender);
	void OnPreferences(Component *pSender);
	void OnSettingsSaved(Component *pSender);

	Taskbar *pTaskbar;
	DesktopEntry *pEntries;
	uint uCount;
	int iSelected;			//-1 for none.
	uint uSignature;
	uint uChanges;			//Of the disk when Contents was read, 0 if it does not tell.
	ui64 uSettingsSize;		//Of Settings.yaml when it was read, 0 without the file.
	SYSFILETIME SettingsTime;
	Timer Checker;			//Looks for new files in Contents, and at Settings.yaml.
	ContextMenu Menu;		//Of the icon that is selected.
	ContextMenu EmptyMenu;	//Where there is no icon.
	FileCommands Files;

	//Dragging, with the mouse in the control.
	bool bPressed;			//A button is down on it.
	bool bDropping;			//Something is dragged over it, here:
	int iDropX;
	int iDropY;
	int iGrabX;				//Where the icon was taken, in its cell.
	int iGrabY;
	int iPressedEntry;		//Of the last press, for the double click.
	int iNewColumn;			//Where new icons go, -1 for the first free cell.
	int iNewRow;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Background : public Form {
public:
	Background(Taskbar *pTaskbar);

	IconView View;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnResize(void);
	virtual void OnScreenSize(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
