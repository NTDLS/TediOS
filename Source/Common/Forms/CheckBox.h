////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_CHECKBOX_H_
#define _FORMS_CHECKBOX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CheckBox: a box with a text, that a click or Space checks and unchecks. CheckedChanged tells when it changed, also
        by SetChecked(). It is as wide as its text, unless SetAutoSize(false).
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHECKBOX_SIZE	14

class CheckBox : public Control {
public:
	CheckBox(void);

	void SetChecked(bool bChecked);
	bool Checked(void) { return this->bChecked; }

	//Only the box, CHECKBOX_SIZE wide and high, for other controls that have them.
	static void DrawBox(Painter *pPainter, int iX, int iY, bool bChecked, bool bEnabled, bool bHot = false, bool bPressed = false);
	void SetAutoSize(bool bAutoSize);

	EventHandler CheckedChanged;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnClick(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnMouseEnter(void);
	virtual void OnMouseLeave(void);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnTextChanged(void);
	virtual void OnFontChanged(void);

private:
	void Fit(void);

	bool bChecked;
	bool bAutoSize;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
