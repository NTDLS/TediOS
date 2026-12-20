////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _THEME_H_
#define _THEME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The colors and sizes that the graphical applications share, so that they look like they belong together.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Canvas.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_WINDOW		RGB(255, 255, 255)
#define COLOR_TEXT			RGB(0, 0, 0)
#define COLOR_GRAY_TEXT		RGB(128, 128, 128)
#define COLOR_TITLE			RGB(0, 84, 153)
#define COLOR_TITLE_TEXT	RGB(255, 255, 255)
#define COLOR_FACE			RGB(240, 240, 240)
#define COLOR_HEADER		RGB(228, 228, 228)
#define COLOR_BORDER		RGB(160, 160, 160)
#define COLOR_SELECT		RGB(0, 120, 215)
#define COLOR_SELECT_TEXT	RGB(255, 255, 255)
#define COLOR_SELECT_DIM	RGB(204, 228, 247)	//Selected, but something else has the focus.
#define COLOR_SCROLL		RGB(232, 232, 232)
#define COLOR_THUMB			RGB(176, 176, 176)
#define COLOR_ERROR			RGB(192, 0, 0)

//Forms: the frame of a form, buttons and menus.
#define COLOR_FRAME					RGB(100, 100, 100)	//The line around a form.
#define COLOR_TITLE_INACTIVE		RGB(204, 204, 204)
#define COLOR_TITLE_INACTIVE_TEXT	RGB(80, 80, 80)
#define COLOR_TITLE_HOT				RGB(30, 110, 180)	//A title bar button under the mouse.
#define COLOR_TITLE_PRESSED			RGB(0, 60, 110)
#define COLOR_CLOSE_HOT				RGB(232, 17, 35)
#define COLOR_CLOSE_PRESSED			RGB(160, 10, 20)
#define COLOR_BUTTON				RGB(225, 225, 225)
#define COLOR_BUTTON_BORDER			RGB(173, 173, 173)
#define COLOR_BUTTON_HOT			RGB(229, 241, 251)
#define COLOR_BUTTON_PRESSED		RGB(204, 228, 247)
#define COLOR_MENU_HOT				RGB(145, 201, 247)
#define COLOR_DESKTOP				RGB(48, 96, 128)	//A desktop that an application with forms made for itself.

#define UI_ROW_HEIGHT		18	//A line of text in lists and dialogs.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
