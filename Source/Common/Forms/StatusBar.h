////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_STATUSBAR_H_
#define _FORMS_STATUSBAR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    StatusBar: a line at the bottom of a form, see Form::SetStatusBar(). Its text is at the left, and panels of a fixed
        width are at the right, in the order they were added:

            this->Status.SetText("Ready");
            this->iLinePanel = this->Status.AddPanel(120);
            this->Status.SetPanelText(this->iLinePanel, "Line 1");
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STATUSBAR_HEIGHT		22
#define STATUSBAR_MAX_PANELS	6

class StatusBar : public Control {
public:
	StatusBar(void);
	virtual ~StatusBar(void);

	int AddPanel(int iWidth);		//Returns its index, -1 if there are too many.
	void SetPanelText(int iPanel, const char *sText);
	const char *PanelText(int iPanel);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnTextChanged(void);

private:
	int iPanelCount;
	int iPanelWidths[STATUSBAR_MAX_PANELS];
	char *sPanelTexts[STATUSBAR_MAX_PANELS];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
