////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SLIDER_H_
#define _FORMS_SLIDER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Slider: a line with a knob, to choose a value that does not have to be exact, like a volume.

            this->Volume.SetRange(0, 100);
            this->Volume.SetSteps(1, 10);
            this->Volume.Changed.Add(this, &MainForm::OnVolume);	//Value() changed by the user.

    A click on the line brings the knob there. The arrow keys and the wheel make a small step, Page Up and Page Down a large one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Slider : public Control {
public:
	Slider(void);

	void SetRange(int iMinimum, int iMaximum);	//0 to 100 by default.
	int Minimum(void) { return this->iMinimum; }
	int Maximum(void) { return this->iMaximum; }
	void SetSteps(int iSmall, int iLarge);
	void SetValue(int iValue);				//Kept inside the range. Does not raise the events.
	int Value(void) { return this->iValue; }
	bool IsDragging(void) { return this->bDragging; }

	EventHandler Changed;					//Also for every bit that the knob is dragged.
	EventHandler Chosen;					//The user is done: once after dragging, and after each key.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual void OnMouseEnter(void);
	virtual void OnMouseLeave(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);

private:
	int Track(void);						//How far the knob can go, in pixels.
	int Clamp(long iValue);
	bool MoveTo(long iValue);				//By the user. False if it is there already.
	void MoveToMouse(int iX);

	int iMinimum;
	int iMaximum;
	int iSmallStep;
	int iLargeStep;
	int iValue;
	bool bDragging;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
