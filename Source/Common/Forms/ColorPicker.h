////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_COLORPICKER_H_
#define _FORMS_COLORPICKER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ColorPicker: chooses a color, from two rows of squares, or by typing it like "#306080" at the right of them.

            this->Back.SetColors(gColors, 16);			//Without this it has colors of its own.
            this->Back.SetColor(RGB(48, 96, 128));
            this->Back.ColorChanged.Add(this, &MainForm::OnColor);	//this->Back.Color()

    The arrow keys choose a square while the squares have the focus. While what is typed is no color, IsValid() is false, and Color() is the last one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "TextBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLORPICKER_COLUMNS		8
#define COLORPICKER_ROWS		2
#define COLORPICKER_WIDTH		312		//The size that it has at first.
#define COLORPICKER_HEIGHT		52

class ColorPicker;

//The squares.
class ColorSquares : public Control {
public:
	ColorSquares(ColorPicker *pPicker);

	const uint *pColors;		//0x00RRGGBB
	int iCount;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	Rect Square(int iIndex);
	int Selected(void);			//-1 if the color is none of them.

	ColorPicker *pPicker;
};

class ColorPicker : public Control {
public:
	ColorPicker(void);

	void SetColors(const uint *pColors, int iCount);	//0x00RRGGBB, not copied. At most COLORPICKER_COLUMNS * COLORPICKER_ROWS.
	void SetColor(uint uColor);							//0x00RRGGBB
	uint Color(void) { return this->uColor; }
	bool IsValid(void) { return this->bValid; }

	EventHandler ColorChanged;							//Also by SetColor().

private:
	void OnTyped(Component *pSender);

	ColorSquares Squares;
	TextBox Hex;
	uint uColor;
	bool bValid;
	bool bSetting;				//The text changes by SetColor().
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
