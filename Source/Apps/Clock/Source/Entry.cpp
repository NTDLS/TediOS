////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CLOCK_ENTRY_CPP_
#define _CLOCK_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A clock with hands, in a form that can be resized: the face is a control of its own that fills the form. An example
        of a control that draws itself, and of a Timer.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//sin(i * 6 degrees) * 1000: the 60 minutes around the face. cos(i) is sin(i + 15).
static const short gSine[60] = {
	0, 105, 208, 309, 407, 500, 588, 669, 743, 809, 866, 914, 951, 978, 995,
	1000, 995, 978, 951, 914, 866, 809, 743, 669, 588, 500, 407, 309, 208, 105,
	0, -105, -208, -309, -407, -500, -588, -669, -743, -809, -866, -914, -951, -978, -995,
	-1000, -995, -978, -951, -914, -866, -809, -743, -669, -588, -500, -407, -309, -208, -105
};

#define COLOR_FACE_BACK		RGB(250, 250, 250)
#define COLOR_SECOND_HAND	RGB(200, 30, 30)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ClockFace : public Control {
public:
	ClockFace(void)
	{
		this->iHour = 0;
		this->iMinute = 0;
		this->iSecond = 0;
	}

	void SetTime(const SystemTime *pTime)
	{
		this->iHour = pTime->Hour;
		this->iMinute = pTime->Minute;
		this->iSecond = pTime->Second;
		this->Invalidate();
	}

protected:
	virtual void OnPaint(Painter *pPainter)
	{
		Control::OnPaint(pPainter);
		const int iCenterX = this->iWidth / 2;
		const int iCenterY = this->iHeight / 2;
		const int iRadius = ((this->iWidth < this->iHeight) ? this->iWidth : this->iHeight) / 2 - 6;
		if(iRadius < 20)
		{
			return;
		}

		//The rim and the marks.
		for(int iMinute = 0; iMinute < 60; iMinute++)
		{
			const int iNext = (iMinute + 1) % 60;
			pPainter->DrawLine(iCenterX + X(iMinute, iRadius), iCenterY + Y(iMinute, iRadius),
				iCenterX + X(iNext, iRadius), iCenterY + Y(iNext, iRadius), COLOR_FRAME);
			const int iInner = (iMinute % 5) ? iRadius - 4 : iRadius - 12;
			pPainter->DrawLine(iCenterX + X(iMinute, iInner), iCenterY + Y(iMinute, iInner),
				iCenterX + X(iMinute, iRadius - 1), iCenterY + Y(iMinute, iRadius - 1), COLOR_TEXT);
		}

		//The hour hand moves on with the minutes, in steps of 12 minutes.
		const int iHourStep = (this->iHour % 12) * 5 + this->iMinute / 12;
		this->Hand(pPainter, iCenterX, iCenterY, iHourStep, iRadius * 5 / 10, 2, COLOR_TEXT);
		this->Hand(pPainter, iCenterX, iCenterY, this->iMinute, iRadius * 8 / 10, 1, COLOR_TEXT);
		this->Hand(pPainter, iCenterX, iCenterY, this->iSecond, iRadius * 9 / 10, 0, COLOR_SECOND_HAND);
		pPainter->FillRect(iCenterX - 3, iCenterY - 3, 7, 7, COLOR_SECOND_HAND);
	}

private:
	static int X(int iStep, int iLength) { return gSine[iStep % 60] * iLength / 1000; }
	static int Y(int iStep, int iLength) { return -gSine[(iStep + 15) % 60] * iLength / 1000; }

	//A line from the middle, iThick pixels to each side.
	void Hand(Painter *pPainter, int iCenterX, int iCenterY, int iStep, int iLength, int iThick, uint uColor)
	{
		for(int iOffsetX = -iThick; iOffsetX <= iThick; iOffsetX++)
		{
			for(int iOffsetY = -iThick; iOffsetY <= iThick; iOffsetY++)
			{
				pPainter->DrawLine(iCenterX + iOffsetX, iCenterY + iOffsetY,
					iCenterX + iOffsetX + X(iStep, iLength), iCenterY + iOffsetY + Y(iStep, iLength), uColor);
			}
		}
	}

	int iHour;
	int iMinute;
	int iSecond;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ClockForm : public Form {
public:
	ClockForm(void)
	{
		this->SetText("Clock");
		this->SetClientSize(220, MAINMENU_HEIGHT + 250);
		this->SetMinimumSize(160, MAINMENU_HEIGHT + 190);
		this->Bar.Add("&Help")->Add("&About " TOS_APP_NAME, this, &ClockForm::OnAbout);
		this->SetMainMenu(&this->Bar);

		this->Face.SetBackColor(COLOR_FACE_BACK);
		this->Face.SetBounds(0, MAINMENU_HEIGHT, 220, 220);
		this->Face.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Digital.SetAutoSize(false);
		this->Digital.SetTextAlign(TEXTALIGN_CENTER);
		this->Digital.SetBounds(0, MAINMENU_HEIGHT + 227, 220, Painter::LineHeight());
		this->Digital.SetAnchor(ANCHOR_LEFT | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Add(&this->Face);
		this->Add(&this->Digital);

		this->Ticker.SetInterval(1000);
		this->Ticker.Tick.Add(this, &ClockForm::OnTick);
		this->Ticker.Start();
		this->OnTick(NULL);
	}

private:
	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	void OnTick(Component *pSender)
	{
		SystemTime Time;
		GetTime(&Time);
		this->Face.SetTime(&Time);
		Application::RefreshPrefs();
		char sTime[PREFERENCES_TEXT_SIZE];
		Application::Prefs()->FormatTime(&Time, true, sTime, sizeof(sTime));
		this->Digital.SetText(sTime);
	}

	MainMenu Bar;
	ClockFace Face;
	Label Digital;
	Timer Ticker;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	ClockForm Main;
	return Application::Run(&Main);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
