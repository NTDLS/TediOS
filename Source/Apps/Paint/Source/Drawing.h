////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAINT_DRAWING_H_
#define _PAINT_DRAWING_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Drawing: the picture that Paint edits, what can be drawn on it, and undo. It knows nothing of windows and the mouse.

    Everything that changes the picture is one step for undo, from Begin() to End():

        Drawing.Begin();
        Drawing.Stroke(iX1, iY1, iX2, iY2, uColor, iWidth);		//The pencil: any number of these.
        Drawing.End();

    The shapes are different: each call replaces the one before in the same step, so a shape can follow the mouse. Cancel() instead of
        End() puts everything back. Changed() is the part of the picture to draw again on the screen, since the last time it was asked.
    Colors are ARGB, and replace what is there: 0 makes pixels transparent.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Painter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DRAWING_MAX_STEPS	100
#define DRAWING_UNDO_SIZE	(32 * 1024 * 1024)	//All steps together. The last one is always kept.

#define SHAPE_LINE			0
#define SHAPE_RECTANGLE		1
#define SHAPE_ELLIPSE		2

class Drawing {
public:
	Drawing(void);
	~Drawing(void);

	//These start again, without undo. False: there is not enough memory, or the file is no picture (Error() says why), and the
	//picture that was there stays.
	bool New(int iWidth, int iHeight, uint uColor);
	bool Load(const char *sPath);
	const char *Error(void) { return this->sError; }

	Image *Picture(void) { return this->pPicture; }
	bool HasTransparency(void);

	bool Begin(void);			//False while a step has begun already.
	bool HasBegun(void) { return this->bBegun; }
	void Stroke(int iX1, int iY1, int iX2, int iY2, uint uColor, int iWidth);	//A line with round ends.
	void Shape(uint uShape, int iX1, int iY1, int iX2, int iY2, uint uColor, int iWidth);	//SHAPE_*, instead of the last one.
	bool Fill(int iX, int iY, uint uColor);		//All that is connected and has the same color. False: not enough memory.
	void End(void);
	void Cancel(void);

	//A step of its own. The picture stays at the top left, new parts get uColor.
	bool Resize(int iWidth, int iHeight, uint uColor);

	bool CanUndo(void) { return this->iPosition > 0 && !this->bBegun; }
	bool CanRedo(void) { return this->iPosition < this->iCount && !this->bBegun; }
	void Undo(void);
	void Redo(void);
	bool IsModified(void) { return this->iPosition != this->iSaved; }
	void SetSaved(void) { this->iSaved = this->iPosition; }

	Rect Changed(void);

private:
	//What a part of the picture was before the step, or after it once it is undone. Undo and redo swap the two.
	struct STEP {
		Rect rArea;
		uint *pPixels;
		int iWidth;			//Of the whole picture. When they are not the ones of now, rArea is all of it.
		int iHeight;
	};

	bool Start(Image *pNew);						//With this picture, which it owns from now on.
	void Dot(int iX, int iY, uint uColor, int iWidth);
	void Span(int iY, int iLeft, int iRight, uint uColor);	//Both included, cut off at the sides.
	void Ellipse(const Rect &rArea, uint uColor, int iWidth);
	void Touch(const Rect &rArea);					//It changed.
	void Restore(void);								//What the step changed so far.
	bool AddStep(const Rect &rArea, const uint *pPixels, int iWidth, int iHeight);
	void FreeSteps(int iFrom);						//This one and all after it.
	void Swap(STEP *pStep);
	static uint StepSize(const STEP *pStep);

	Image *pPicture;
	uint *pBefore;			//The picture as it was when the step began.
	bool bBegun;
	Rect rStep;				//What the step changed.
	Rect rChanged;			//For Changed().
	const char *sError;

	STEP Steps[DRAWING_MAX_STEPS];
	int iCount;
	int iPosition;			//The steps before it are done, the ones after it are undone.
	int iSaved;				//The position that is in the file, -1 when it can not be reached any more.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
