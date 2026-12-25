////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _THEME_H_
#define _THEME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The colors and sizes that the graphical applications share, so that they look like they belong together. The user chooses the theme that
        the colors come from.

    COLOR_CONTENT, COLOR_TEXT and so on are the names of THEME_COLOR_LIST in "Common/Application/API/Theme.h", which says what each one is for.
        Give them to Painter or Canvas like any color. To calculate with one, get its value with Theme::Color(COLOR_CONTENT).
        COLOR_CONTENT is not always light, and COLOR_TEXT not always dark: for black on white, use RGB() for both.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Canvas.h"
#include "../Application/API/Theme.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define THEME_ENTRY(uName, sName, uLight)	COLOR_##uName = THEME_COLOR(THEME_##uName),
enum {
	THEME_COLOR_LIST(THEME_ENTRY)
	COLOR_DESKTOP = RGB(48, 96, 128)	//A desktop that has no color of its own. The same in all themes.
};
#undef THEME_ENTRY

#define UI_ROW_HEIGHT		18	//A line of text in lists and dialogs.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
