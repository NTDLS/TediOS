////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MODELVIEW_MODELBOX_CPP_
#define _MODELVIEW_MODELBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ModelBox.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "ModelBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TURN_SPEED			0.6f	//Radians for each second.
#define DRAG_SPEED			0.01f	//Radians for each pixel.
#define MODEL_SIZE			2.0f
#define FIRST_DISTANCE		2.7f
#define MIN_DISTANCE		1.3f
#define MAX_DISTANCE		12.0f

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ModelBox::ModelBox(void)
{
	this->bTurning = true;
	this->bPicture = true;
	this->bLoadedPicture = false;
	this->uColor = RGB(120, 165, 215);
	this->Scene.SetBackground(RGB(38, 44, 60), RGB(120, 130, 150));
	this->Scene.SetLight(Vector3(-0.5f, 0.8f, -0.7f), 0.25f);
	this->Restart();
}

void ModelBox::Restart(void)
{
	this->fYaw = 0.4f;
	this->fPitch = -0.3f;
	this->fDistance = FIRST_DISTANCE;
}

void ModelBox::Zoom(float fFactor)
{
	this->fDistance = GameMath::Clamp(this->fDistance / fFactor, MIN_DISTANCE, MAX_DISTANCE);
}

bool ModelBox::Load(const char *sPath)
{
	this->bLoadedPicture = false;
	const bool bLoaded = this->Model.Load(sPath);
	if(bLoaded)
	{
		this->Model.Fit(MODEL_SIZE);
		char sPicture[APPLICATION_MAX_PATH];
		strcpy(sPicture, sPath);
		const int iDot = LastIndexOf(sPicture, '.');
		if(iDot >= 0 && iDot + 5 <= APPLICATION_MAX_PATH)
		{
			strcpy(sPicture + iDot, ".png");
			this->bLoadedPicture = this->Picture.Load(sPicture);
		}
	}
	this->Restart();
	return bLoaded;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ModelBox::OnUpdate(float fSeconds)
{
	if(this->bTurning)
	{
		this->fYaw = GameMath::WrapAngle(this->fYaw + fSeconds * TURN_SPEED);
	}
}

void ModelBox::OnRender(Painter *pPainter)
{
	this->Scene.Begin(this->Pixels(), this->ViewWidth(), this->ViewHeight());
	this->Scene.SetCamera(Vector3(0.0f, 0.0f, -this->fDistance), 0.0f, 0.0f);
	const Matrix3D mWorld = Matrix3D::RotateX(this->fPitch) * Matrix3D::RotateY(this->fYaw);
	if(this->bPicture && this->bLoadedPicture)
	{
		this->Scene.Draw(&this->Model, mWorld, &this->Picture);
	}
	else{
		this->Scene.Draw(&this->Model, mWorld, this->uColor);
	}
	this->Scene.End();
	if(this->ErrorText()[0])
	{
		pPainter->DrawTextAligned(Rect(0, 0, this->ViewWidth(), this->ViewHeight()), this->ErrorText(), RGB(255, 255, 255), TEXTALIGN_CENTER);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ModelBox::OnMouseDown(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseDown(pMouse);
	this->iMouseX = pMouse->iX;
	this->iMouseY = pMouse->iY;
}

//The side in front follows the mouse. It stops turning by itself, else it would move away again.
void ModelBox::OnMouseMove(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseMove(pMouse);
	if(pMouse->uButtons & MOUSEBUTTON_LEFT)
	{
		this->bTurning = false;
		this->fYaw = GameMath::WrapAngle(this->fYaw - (float)(pMouse->iX - this->iMouseX) * DRAG_SPEED);
		this->fPitch = GameMath::Clamp(this->fPitch - (float)(pMouse->iY - this->iMouseY) * DRAG_SPEED, -PI / 2.0f, PI / 2.0f);
		this->iMouseX = pMouse->iX;
		this->iMouseY = pMouse->iY;
	}
}

bool ModelBox::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	this->Zoom((pMouse->iWheel < 0) ? 1.15f : 1.0f / 1.15f);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
