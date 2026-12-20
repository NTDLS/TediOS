////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MODELVIEW_MODELBOX_H_
#define _MODELVIEW_MODELBOX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ModelBox: the control with the model. It turns by itself until the mouse drags it, and the wheel zooms.
    The texture is the picture next to the model with the same name, like Rocket.png for Rocket.obj. Without one, it has one color.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game3D/Game3D.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ModelBox : public GameView {
public:
	ModelBox(void);

	bool Load(const char *sPath);		//False: ErrorText() says why, and it is displayed too.
	const char *ErrorText(void) const { return this->Model.ErrorText(); }
	void Restart(void);					//Seen from the front, at the size of the window.
	void Zoom(float fFactor);			//Above 1 is closer.
	void SetColor(uint uColor) { this->uColor = uColor; }

	const Mesh *Shape(void) const { return &this->Model; }
	bool HasPicture(void) const { return this->bLoadedPicture; }

	bool bTurning;
	bool bPicture;						//Displays the texture, if there is one.

protected:
	virtual void OnUpdate(float fSeconds);
	virtual void OnRender(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);

private:
	Renderer3D Scene;
	Mesh Model;
	Texture Picture;
	bool bLoadedPicture;
	uint uColor;
	float fYaw;
	float fPitch;
	float fDistance;
	int iMouseX;						//Of the last event, while it is dragged.
	int iMouseY;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
