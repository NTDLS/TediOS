////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SCROLLBAR_H_
#define _FORMS_SCROLLBAR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ScrollBar: a bar with a thumb, for a control that displays part of something larger, like ListBox. The value goes from
        0 to Maximum() - Page(): Maximum is how much there is (lines, pixels), Page how much can be seen at once.

            this->Bar.SetRange(iLineCount, iVisibleLines);
            this->Bar.Scroll.Add(this, &MyControl::OnScroll);	//Value() changed by the user.

    The arrows step by SmallChange(), a click beside the thumb by a page, and the thumb can be dragged.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SCROLLBAR_SIZE	16		//The width of a vertical one, the height of a horizontal one.

class ScrollBar : public Control {
public:
	ScrollBar(bool bVertical = true);

	void SetRange(int iMaximum, int iPage);
	int Maximum(void) { return this->iMaximum; }
	int Page(void) { return this->iPage; }
	bool IsNeeded(void) { return this->iMaximum > this->iPage; }	//Not everything can be seen.
	void SetValue(int iValue);			//Kept inside the range. Does not raise Scroll.
	int Value(void) { return this->iValue; }
	void SetSmallChange(int iChange) { this->iSmallChange = iChange; }
	int SmallChange(void) { return this->iSmallChange; }

	EventHandler Scroll;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);

private:
	int Length(void) { return this->bVertical ? this->iHeight : this->iWidth; }
	int Track(void);					//The room between the arrows.
	void Thumb(int *pStart, int *pSize);	//Along the track, from its start.
	void ScrollTo(int iValue);			//And raises Scroll if it changed.
	void PaintArrow(Painter *pPainter, int iAt, bool bForward);

	bool bVertical;
	int iMaximum;
	int iPage;
	int iValue;
	int iSmallChange;
	int iDragOffset;	//Where the thumb was grabbed, -1 if it is not being dragged.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
