////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_THEME_H_
#define _API_THEME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Theme: the colors that all graphical applications share. They come from a file of AppData\Desktop\Themes, the one that "theme" in
        System\Preferences.yaml names. A color that the file does not have is the one of the list below, which is the light theme.

    An application uses COLOR_CONTENT, COLOR_TEXT and so on of "Common/UI/Theme.h". Those are no colors, but say which color of the theme it is:
        Painter and Canvas look it up when they draw. So a form that keeps COLOR_CONTENT has the right color after the user
        chose another theme, and only has to be drawn again, which the Forms library does.

            pPainter->FillRect(0, 0, 10, 10, COLOR_CONTENT);		//Looks it up.
            const uint uColor = Theme::Color(COLOR_CONTENT);		//0x00RRGGBB, only needed to calculate with it.

    See Documentation/Guide/Themes.md for the files, and what each color is for.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"
#include "Preferences.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//ENTRY(The name in the source, the name in the files, the light color)
#define THEME_COLOR_LIST(ENTRY) \
	/*Text, lists and dialogs.*/ \
	ENTRY(CONTENT,				"content",				0xFFFFFF)	/*Behind text and lists.*/ \
	ENTRY(TEXT,					"text",					0x000000) \
	ENTRY(GRAY_TEXT,			"grayText",				0x808080)	/*Disabled, or less important.*/ \
	ENTRY(FACE,					"face",					0xF0F0F0)	/*Behind buttons and labels.*/ \
	ENTRY(HEADER,				"header",				0xE4E4E4)	/*The head of a list, and the lines of a grid.*/ \
	ENTRY(BORDER,				"border",				0xA0A0A0) \
	ENTRY(LINE,					"line",					0xD2D4D8)	/*Thin lines, lighter than a border.*/ \
	ENTRY(SELECT,				"select",				0x0078D7) \
	ENTRY(SELECT_TEXT,			"selectText",			0xFFFFFF) \
	ENTRY(SELECT_DIM,			"selectDim",			0xCCE4F7)	/*Selected, but something else has the focus. With TEXT on it.*/ \
	ENTRY(ERROR,				"error",				0xC00000)	/*Text of an error.*/ \
	ENTRY(LINK,					"link",					0x005CB8) \
	ENTRY(DROP,					"drop",					0xFFE28C)	/*Something is dragged over it. With TEXT on it.*/ \
	/*The parts of controls.*/ \
	ENTRY(GLYPH,				"glyph",				0x404040)	/*Arrows, and + and - of a tree.*/ \
	ENTRY(SCROLL,				"scroll",				0xE8E8E8) \
	ENTRY(THUMB,				"thumb",				0xB0B0B0) \
	ENTRY(THUMB_PRESSED,		"thumbPressed",			0x828282) \
	ENTRY(BUTTON,				"button",				0xE1E1E1) \
	ENTRY(BUTTON_BORDER,		"buttonBorder",			0xADADAD) \
	ENTRY(BUTTON_HOT,			"buttonHot",			0xE5F1FB)	/*Under the mouse.*/ \
	ENTRY(BUTTON_PRESSED,		"buttonPressed",		0xCCE4F7) \
	ENTRY(CHECK_BORDER,			"checkBorder",			0x333333) \
	ENTRY(MENU_HOT,				"menuHot",				0x91C9F7) \
	ENTRY(PROGRESS,				"progress",				0x06B025) \
	/*The frame of a form.*/ \
	ENTRY(FRAME,				"frame",				0x646464)	/*The line around it.*/ \
	ENTRY(TITLE,				"title",				0x005499) \
	ENTRY(TITLE_TEXT,			"titleText",			0xFFFFFF) \
	ENTRY(TITLE_INACTIVE,		"titleInactive",		0xCCCCCC) \
	ENTRY(TITLE_INACTIVE_TEXT,	"titleInactiveText",	0x505050) \
	ENTRY(TITLE_HOT,			"titleHot",				0x1E6EB4)	/*A button of the title bar under the mouse.*/ \
	ENTRY(TITLE_PRESSED,		"titlePressed",			0x003C6E) \
	ENTRY(CLOSE_HOT,			"closeHot",				0xE81123) \
	ENTRY(CLOSE_PRESSED,		"closePressed",			0xA00A14) \
	/*The taskbar.*/ \
	ENTRY(TASKBAR,				"taskbar",				0x202834) \
	ENTRY(TASKBAR_LINE,			"taskbarLine",			0x506078) \
	ENTRY(TASKBAR_HOT,			"taskbarHot",			0x3A485C)	/*Under the mouse, and the active form.*/ \
	ENTRY(TASKBAR_PRESSED,		"taskbarPressed",		0x546680) \
	ENTRY(TASKBAR_TEXT,			"taskbarText",			0xE2E8F0) \
	ENTRY(TASKBAR_DIM,			"taskbarDim",			0x8E9AAC)	/*Of a minimized form.*/ \
	/*Editors, and formatted text.*/ \
	ENTRY(CURRENT_LINE,			"currentLine",			0xF2F7FC) \
	ENTRY(MARK_ERROR,			"markError",			0xD02020)	/*Marks at the left of a line.*/ \
	ENTRY(MARK_WARNING,			"markWarning",			0xE8A800) \
	ENTRY(MARK_BOOKMARK,		"markBookmark",			0x2060D0) \
	ENTRY(MARK_BREAKPOINT,		"markBreakpoint",		0xD02020)	/*Of a debugger, like the next ones.*/ \
	ENTRY(MARK_CURRENT,			"markCurrent",			0xE8A800)	/*The line that is executed next.*/ \
	ENTRY(MARK_CALLER,			"markCaller",			0x30A030)	/*The line with a call that has not returned.*/ \
	ENTRY(STOPPED_LINE,			"stoppedLine",			0xFFF2A8)	/*Behind the text of those two lines.*/ \
	ENTRY(CALLER_LINE,			"callerLine",			0xDDF3D8) \
	ENTRY(SYNTAX_KEYWORD,		"syntaxKeyword",		0x0000D0)	/*Of source code, like the next ones.*/ \
	ENTRY(SYNTAX_STRING,		"syntaxString",		0xA81818) \
	ENTRY(SYNTAX_NUMBER,		"syntaxNumber",		0x007080) \
	ENTRY(SYNTAX_COMMENT,		"syntaxComment",		0x007800) \
	ENTRY(SYNTAX_NAME,			"syntaxName",			0x800080) \
	ENTRY(CODE_BACK,			"codeBack",				0xF4F5F7)	/*Behind a block of code in a text.*/ \
	ENTRY(CODE_WORD_BACK,		"codeWordBack",			0xEAEDF0)	/*Behind code in a line of text.*/ \
	ENTRY(QUOTE,				"quote",				0x606060)

#define THEME_ENTRY(uName, sName, uLight)	THEME_##uName,
enum {
	THEME_COLOR_LIST(THEME_ENTRY)
	THEME_COLOR_COUNT
};
#undef THEME_ENTRY

#define THEME_MARKER			0x01u	//The top byte of a COLOR_*. It is 0 in a color, and 0xFF in COLOR_PARENT.
#define THEME_COLOR(uIndex)		((THEME_MARKER << 24) | (uIndex))

#define THEME_DIRECTORY			"AppData\\Desktop\\Themes"
#define THEME_EXTENSION			".yaml"

typedef struct _tag_Theme_Info {
	char sFile[PREFERENCES_VALUE_SIZE];		//What "theme" in Preferences.yaml is, like "Dark" for Dark.yaml.
	char sName[PREFERENCES_VALUE_SIZE];		//What the user sees: "name" in the file.
} THEMEINFO;

namespace Theme {
	uint Value(uint uIndex);				//The color of a THEME_*, 0x00RRGGBB.

	//The color of a COLOR_*. Any other color stays as it is.
	inline uint Color(uint uColor)
	{
		return ((uColor >> 24) == THEME_MARKER) ? Value(uColor & 0x00FFFFFF) : uColor;
	}

	//Reads the theme that the preferences name if it is another one, or if its file has changed, or always with bAlways. True if a color is
	//	another one now: draw everything again. The Forms library calls it. Another application calls it when it starts.
	bool Refresh(const Preferences *pPrefs, bool bAlways = false);

	uint List(THEMEINFO *pOut, uint uMaxCount);	//The themes that there are, by the name of the file. Returns how many it wrote.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
