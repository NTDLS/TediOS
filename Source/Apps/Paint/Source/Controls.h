////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAINT_CONTROLS_H_
#define _PAINT_CONTROLS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The controls of Paint:

    PaintView   The picture, on which the mouse draws with the tool, the width and the colors that are set. The left button draws with the
                first color, the right one with the second.
    ToolBox     The tools, one below the other.
    WidthBox    The widths of the line.
    Palette     The two colors that are used, and the ones to choose from: with the left button the first, with the right one the second.
    SizeForm    Asks for the size of the picture.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "Drawing.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TOOL_PENCIL		0
#define TOOL_ERASER		1
#define TOOL_LINE		2
#define TOOL_RECTANGLE	3
#define TOOL_ELLIPSE	4
#define TOOL_FILL		5
#define TOOL_PICK		6
#define TOOL_COUNT		7

#define WIDTH_COUNT		5

extern const char *const gToolNames[TOOL_COUNT];	//With the "&" for menus.
extern const int gWidths[WIDTH_COUNT];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PaintView : public ImageBox {
public:
	PaintView(Drawing *pDrawing);

	void Refresh(void);			//Displays what changed in the drawing. After everything that changes it.
	void Stop(void);			//Ends what is being drawn now.

	uint uTool;					//TOOL_*
	int iLineWidth;
	uint uColors[2];			//ARGB, for the left and the right button.

	bool bInside;				//The mouse is on the picture, at this pixel.
	int iPixelX;
	int iPixelY;

	EventHandler Moved;			//The mouse.
	EventHandler Drawn;			//Something was drawn.
	EventHandler Picked;		//The picker changed uColors.

protected:
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void Draw(bool bFirst, bool bShift);	//To iPixelX and iPixelY.
	void Pick(void);

	Drawing *pDrawing;
	uint uButton;				//That was pressed, 0 for none.
	int iStartX;				//Where it was pressed, for the shapes.
	int iStartY;
	int iLastX;					//Of the pencil.
	int iLastY;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ToolBox : public Control {
public:
	ToolBox(void);
	void Select(uint uTool);
	uint Selected(void) { return this->uSelected; }
	static int BoxHeight(void);

	EventHandler Changed;		//By the user.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);

private:
	void DrawTool(Painter *pPainter, uint uTool, int iX, int iY);	//16 pixels.

	uint uSelected;
};

class WidthBox : public Control {
public:
	WidthBox(void);
	int LineWidth(void) { return gWidths[this->iSelected]; }
	static int BoxHeight(void);

	EventHandler Changed;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);

private:
	int iSelected;
};

class Palette : public Control {
public:
	Palette(void);
	void SetColors(uint uFirst, uint uSecond);	//ARGB.
	uint Color(int iIndex) { return this->uColors[iIndex]; }	//0 or 1.
	static int BoxHeight(void);

	EventHandler Changed;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);

private:
	static Rect CellRect(int iCell);
	static void DrawColor(Painter *pPainter, const Rect &rArea, uint uColor);

	uint uColors[2];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SizeForm : public Form {
public:
	SizeForm(void);
	bool Ask(Form *pOwner, int *pWidth, int *pHeight);	//Starts with these. False if the user cancelled.

private:
	void OnOk(Component *pSender);

	Label WidthLabel;
	TextBox WidthText;
	Label HeightLabel;
	TextBox HeightText;
	Label Hint;
	Button Ok;
	Button Cancel;
	int iNewWidth;
	int iNewHeight;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
