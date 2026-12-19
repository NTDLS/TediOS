////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_GAMEVIEW_H_
#define _GAME_GAMEVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    GameView: a control that is drawn again all the time, 60 times a second. A game derives from it:

            class SnakeView : public GameView {
            protected:
                virtual void OnUpdate(float fSeconds)	//Move everything, for the time since the last frame.
                {
                    if(this->IsKeyDown(KEY_ARROWLEFT)) ...
                }
                virtual void OnRender(Painter *pPainter)	//Draw all of it.
                {
                    pPainter->FillRect(0, 0, this->ViewWidth(), this->ViewHeight(), RGB(0, 0, 0));
                }
            };

    Start() starts it. With SetResolution() the picture keeps its size, and is stretched to the control with black bars
        where it does not fit. Without it, it has the size of the control.
    Key presses also come to OnKeyDown(), like for every control: use that for what one press does, and IsKeyDown() for
        what happens as long as a key is down.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define GAMEVIEW_MAX_STEP	0.1f	//Seconds. A longer time between two frames counts as this, so that nothing jumps.

class GameView : public Control {
public:
	GameView(void);
	virtual ~GameView(void);

	void SetResolution(int iWidth, int iHeight);	//0, 0 is the size of the control.
	int ViewWidth(void) { return this->iViewWidth; }	//Of the picture.
	int ViewHeight(void) { return this->iViewHeight; }

	void SetFrameRate(int iFrames);			//For each second, 60 by default. 0 is as many as possible.
	void Start(void);
	void Stop(void);						//The last frame stays. RenderNow() draws another one.
	bool IsRunning(void) { return this->Clock.Enabled(); }
	void RenderNow(void);
	int FramesPerSecond(void) { return this->iFramesPerSecond; }	//In the last second.

	bool HasKeyboard(void) { return this->bHasKeyboard; }	//False while another window is active: time for a pause.
	bool IsKeyDown(uint uKey) { return Keyboard::IsDown(&this->Keys, uKey); }	//KEY_*, when the frame started.

	//Hides the pointer, and counts how the mouse moves: for looking around. It ends when another window becomes active.
	bool CaptureMouse(void);
	void ReleaseMouse(void);
	bool IsMouseCaptured(void) { return this->bCaptured; }
	int MouseMoveX(void) { return this->Motion.iX; }		//Since the last frame.
	int MouseMoveY(void) { return this->Motion.iY; }

	//A place in the control, like that of a mouse event, as one in the picture.
	int ToViewX(int iX);
	int ToViewY(int iY);

protected:
	virtual void OnUpdate(float fSeconds) {}
	virtual void OnRender(Painter *pPainter) {}

	//A large line and a small one over a dark band in the middle, like for a pause or the end of a game. In OnRender().
	void DrawMessage(Painter *pPainter, const char *sTitle, const char *sText);

	uint *Pixels(void) { return this->pPixels; }	//The picture, ViewWidth() * ViewHeight(), 0x00RRGGBB.

	virtual void OnPaint(Painter *pPainter);
	virtual void OnResize(void);

private:
	void OnTick(Component *pSender);
	void SetMouseOwner(bool bOwner);
	void SetViewSize(int iWidth, int iHeight);
	Rect Target(void);						//Where the picture is in the control.

	Timer Clock;
	uint *pPixels;
	int iViewWidth;
	int iViewHeight;
	bool bFixedSize;						//SetResolution() was used.
	int iFrameRate;

	uint uLastFrame;						//GetTickCount()
	uint uNextFrame;
	uint uSecondStart;
	int iFrames;							//In this second.
	int iFramesPerSecond;

	KEYSTATE Keys;
	bool bHasKeyboard;
	MOUSEMOTION Motion;
	bool bCaptured;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
