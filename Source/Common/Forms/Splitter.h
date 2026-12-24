////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SPLITTER_H_
#define _FORMS_SPLITTER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Splitter: a bar between two controls that the user drags to give one of them more room. It does not move anything itself: Moved says
        that it was dragged, and the form puts its controls at Position():

            this->Bar.SetLimits(80, 400);
            this->Bar.Moved.Add(this, &MainForm::OnBar);	//this->iListWidth = this->Bar.Position(); this->PlaceControls();
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SPLITTER_SIZE	6

class Splitter : public Control {
public:
	Splitter(bool bVertical = true);			//A vertical bar is dragged to the left and right.

	void SetLimits(int iMinimum, int iMaximum);	//Of Position().
	int Position(void) { return this->iPosition; }	//Where it was dragged to: its left or top side, in the parent.

	EventHandler Moved;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseEnter(void);
	virtual void OnMouseLeave(void);

private:
	bool bVertical;
	bool bDragging;
	int iGrab;			//Where the bar was pressed.
	int iPosition;
	int iMinimum;
	int iMaximum;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
