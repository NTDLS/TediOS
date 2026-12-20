////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_MESSAGEBOX_H_
#define _FORMS_MESSAGEBOX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MessageBox: a text with buttons, over a form that waits until one is clicked. Returns DIALOG_OK, DIALOG_CANCEL,
        DIALOG_YES or DIALOG_NO (see Form.h):

            if(MessageBox::Show(this, "Save the changes?", "Edit", MB_YESNOCANCEL, ICON_QUESTION) == DIALOG_YES) ...

    InputBox: asks for a line of text. sValue is what the box starts with, and gets what was typed if OK was clicked:

            char sName[64] = "New directory";
            if(InputBox::Show(this, "New directory", "The name of the directory:", sName, sizeof(sName))) ...

    Long lines of text are wrapped. The owner can be NULL.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Form.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MB_OK				0
#define MB_OKCANCEL			1
#define MB_YESNO			2
#define MB_YESNOCANCEL		3

class MessageBox {
public:
	//uIcon: ICON_INFORMATION, ICON_WARNING, ICON_ERROR, ICON_QUESTION or ICON_NONE, see Painter.h.
	static int Show(Form *pOwner, const char *sText, const char *sCaption = "", uint uButtons = MB_OK, uint uIcon = ICON_NONE);
};

class InputBox {
public:
	static bool Show(Form *pOwner, const char *sCaption, const char *sPrompt, char *sValue, uint uMaxSize);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
