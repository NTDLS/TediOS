////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MAZE_MAZEVIEW_H_
#define _MAZE_MAZEVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MazeView: the control with the game. It asks the keyboard and the mouse, and draws the display over the picture.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "MazeRenderer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MazeView : public GameView {
public:
	MazeView(void);

	bool Load(void) { return this->Renderer.Load(); }
	const char *ErrorText(void) const { return this->Renderer.ErrorText(); }

	void NewGame(uint uSeed);
	void Pause(void);
	void ToggleMap(void) { this->bMap = !this->bMap; }
	bool IsMapShown(void) const { return this->bMap; }
	MazeWorld *World(void) { return &this->Game; }

	EventHandler GameOver;				//The player died.
	EventHandler LevelDone;

protected:
	virtual void OnUpdate(float fSeconds);
	virtual void OnRender(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);

private:
	void Continue(void);
	void ReadInput(float fSeconds, MAZEINPUT *pInput);
	void ShowEvents(uint uEvents);
	void DrawWeapon(Painter *pPainter);
	void DrawDisplay(Painter *pPainter);
	void DrawMap(Painter *pPainter);
	void DrawState(Painter *pPainter, const char *sTitle, const char *sText);

	MazeWorld Game;
	MazeRenderer Renderer;
	bool bPaused;
	bool bMap;
	bool bButton;						//The left mouse button is down.
	bool bButtonPressed;				//It went down since the last frame: a quick click counts too.
	float fLookUp;						//Lines.
	float fTime;						//Seconds since the application started.
	float fFlash;						//Seconds that are left of these.
	float fHurt;
	float fMessage;
	const char *sMessage;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
