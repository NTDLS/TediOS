////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CUBE_ENTRY_CPP_
#define _CUBE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Cube: a cube that turns. The smallest example of the Game3D library, Demo3D is a larger one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Game3D/Game3D.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VIEW_WIDTH		480
#define VIEW_HEIGHT		360

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CubeView : public GameView {
public:
	CubeView(void)
	{
		this->fAngle = 0.0f;
		this->Cube.CreateBox(2.0f, 2.0f, 2.0f);
		this->Scene.SetBackground(RGB(30, 60, 120), RGB(160, 190, 220));
	}

protected:
	virtual void OnUpdate(float fSeconds)
	{
		this->fAngle = GameMath::WrapAngle(this->fAngle + fSeconds);
	}

	virtual void OnRender(Painter *pPainter)
	{
		this->Scene.Begin(this->Pixels(), this->ViewWidth(), this->ViewHeight());
		this->Scene.LookAt(Vector3(0.0f, 2.0f, -5.0f), Vector3(0.0f, 0.0f, 0.0f));
		this->Scene.Draw(&this->Cube, Matrix3D::RotateY(this->fAngle), RGB(230, 120, 40));
		this->Scene.End();
	}

private:
	Renderer3D Scene;
	Mesh Cube;
	float fAngle;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CubeForm : public Form {
public:
	CubeForm(void)
	{
		this->SetText("Cube");
		this->SetClientSize(VIEW_WIDTH, MAINMENU_HEIGHT + VIEW_HEIGHT);
		this->Bar.Add("&Help")->Add("&About " TOS_APP_NAME, this, &CubeForm::OnAbout);
		this->SetMainMenu(&this->Bar);
		this->View.SetBounds(0, MAINMENU_HEIGHT, VIEW_WIDTH, VIEW_HEIGHT);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Add(&this->View);
		this->View.Start();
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

	MainMenu Bar;
	CubeView View;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	CubeForm Main;
	return Application::Run(&Main);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
