////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEMO3D_CPP_
#define _DEMO3D_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Demo3D: displays what the Game3D library can do, and how fast. W, A, S and D walk, the mouse looks around after a click
        in the picture, and Esc gives it back.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Game3D/Game3D.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WALK_SPEED		4.0f	//Meters for each second.
#define TURN_SPEED		1.8f	//Radians for each second, with the arrow keys.
#define MOUSE_SPEED		0.003f	//Radians for each step of the mouse.
#define EYE_HEIGHT		1.7f
#define FLOOR_SIZE		40.0f

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SceneView : public GameView {
public:
	SceneView(void)
	{
		this->fAngle = 0.0f;
		this->bTurning = true;
		this->Restart();
		this->MakeTextures();

		this->Floor.CreatePlane(FLOOR_SIZE, 20);
		this->Box.CreateBox(1.5f, 1.5f, 1.5f);
		this->Ball.CreateSphere(0.8f, 32);
		this->Ring.CreateRing(1.2f, 0.4f, 48, 24);
		this->Scene.SetBackground(RGB(40, 90, 170), RGB(190, 215, 240));
	}

	void Restart(void)
	{
		this->vPosition = Vector3(0.0f, EYE_HEIGHT, -7.0f);
		this->fYaw = 0.0f;
		this->fPitch = -0.05f;
	}

	Renderer3D Scene;
	bool bTurning;

protected:
	virtual void OnUpdate(float fSeconds)
	{
		this->fYaw += (float)this->MouseMoveX() * MOUSE_SPEED;
		this->fPitch -= (float)this->MouseMoveY() * MOUSE_SPEED;
		this->fYaw += fSeconds * TURN_SPEED * (float)(this->IsKeyDown(KEY_ARROWRIGHT) - this->IsKeyDown(KEY_ARROWLEFT));
		this->fPitch += fSeconds * TURN_SPEED * (float)(this->IsKeyDown(KEY_PAGEUP) - this->IsKeyDown(KEY_PAGEDOWN));
		this->fPitch = GameMath::Clamp(this->fPitch, -1.5f, 1.5f);

		const int iForward = (this->IsKeyDown(KEY_W) || this->IsKeyDown(KEY_ARROWUP)) - (this->IsKeyDown(KEY_S) || this->IsKeyDown(KEY_ARROWDOWN));
		const int iRight = this->IsKeyDown(KEY_D) - this->IsKeyDown(KEY_A);
		const Vector3 vForward(GameMath::Sin(this->fYaw), 0.0f, GameMath::Cos(this->fYaw));
		const Vector3 vRight(vForward.fZ, 0.0f, -vForward.fX);
		this->vPosition = this->vPosition + vForward * ((float)iForward * WALK_SPEED * fSeconds)
			+ vRight * ((float)iRight * WALK_SPEED * fSeconds);

		this->fAngle += this->bTurning ? fSeconds : 0.0f;
	}

	virtual void OnRender(Painter *pPainter)
	{
		this->Scene.Begin(this->Pixels(), this->ViewWidth(), this->ViewHeight());
		this->Scene.SetCamera(this->vPosition, this->fYaw, this->fPitch);

		this->Scene.Draw(&this->Floor, Matrix3D(), &this->Tiles);
		this->Scene.Draw(&this->Ring, Matrix3D::Translate(0.0f, 1.8f, 0.0f) * Matrix3D::RotateY(this->fAngle * 0.7f)
			* Matrix3D::RotateX(this->fAngle), &this->Bricks);
		this->Scene.Draw(&this->Box, Matrix3D::Translate(-3.5f, 1.5f, 1.0f) * Matrix3D::RotateX(this->fAngle * 0.8f)
			* Matrix3D::RotateZ(this->fAngle * 0.5f), &this->Wood);
		this->Scene.Draw(&this->Ball, Matrix3D::Translate(3.5f, 1.2f + GameMath::Abs(GameMath::Sin(this->fAngle * 2.0f)), 1.0f)
			* Matrix3D::RotateY(this->fAngle), &this->Tiles);
		for(int iBox = 0; iBox < 12; iBox++)
		{
			//A circle of boxes, standing on the floor.
			const float fAround = TWO_PI * (float)iBox / 12.0f;
			this->Scene.Draw(&this->Box, Matrix3D::Translate(GameMath::Sin(fAround) * 10.0f, 0.75f, GameMath::Cos(fAround) * 10.0f)
				* Matrix3D::RotateY(fAround), (iBox & 1) ? &this->Bricks : &this->Wood);
		}
		this->Scene.Draw(&this->Ball, Matrix3D::Translate(0.0f, 1.8f, 0.0f) * Matrix3D::Scale(0.5f), RGB(230, 60, 40));
		this->Scene.End();
	}

	virtual void OnMouseDown(const MOUSEEVENT *pMouse)
	{
		GameView::OnMouseDown(pMouse);
		this->CaptureMouse();
	}

	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		if(pKey->uKey == KEY_ESCAPE && this->IsMouseCaptured())
		{
			this->ReleaseMouse();
			return true;
		}
		return GameView::OnKeyDown(pKey);
	}

private:
	void MakeTextures(void)
	{
		Random Dice(1);
		this->Tiles.Create(64, 64);
		this->Bricks.Create(64, 64);
		this->Wood.Create(64, 64);
		for(int iY = 0; iY < 64; iY++)
		{
			for(int iX = 0; iX < 64; iX++)
			{
				const int iPixel = iY * 64 + iX;
				const int iNoise = Dice.Range(-10, 10);

				const int iTile = ((iX < 32) == (iY < 32)) ? 205 : 95;
				this->Tiles.Pixels()[iPixel] = RGB(iTile + iNoise, iTile + iNoise, iTile + 15 + iNoise);

				const bool bMortar = (iY % 16) < 2 || ((iX + ((iY / 16) & 1) * 16) % 32) < 2;
				this->Bricks.Pixels()[iPixel] = bMortar ? RGB(190 + iNoise, 185 + iNoise, 175 + iNoise) : RGB(165 + iNoise, 70 + iNoise, 50 + iNoise);

				const bool bFrame = iX < 6 || iX >= 58 || iY < 6 || iY >= 58 || GameMath::Abs(iX - iY) < 4;
				const int iBoard = bFrame ? 25 : ((iX % 13) == 0) ? -50 : 0;
				this->Wood.Pixels()[iPixel] = RGB(165 + iBoard + iNoise, 115 + iBoard + iNoise, 60 + iBoard + iNoise);
			}
		}
	}

	Mesh Floor;
	Mesh Box;
	Mesh Ball;
	Mesh Ring;
	Texture Tiles;
	Texture Bricks;
	Texture Wood;

	Vector3 vPosition;
	float fYaw;
	float fPitch;
	float fAngle;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MainForm : public Form {
public:
	MainForm(void)
	{
		this->SetText("Demo3D");
		this->SetClientSize(640, 480 + STATUSBAR_HEIGHT + 24);

		ContextMenu *pView = this->Bar.Add("&View");
		this->pTurning = pView->Add("&Turn the objects", this, &MainForm::OnTurning);
		this->pTurning->SetShortcut(KEY_T, KEYMOD_CTRL);
		this->pOneCpu = pView->Add("Use &one CPU", this, &MainForm::OnOneCpu);
		this->pOneCpu->SetShortcut(KEY_O, KEYMOD_CTRL);
		this->pNoLimit = pView->Add("As many &frames as possible", this, &MainForm::OnNoLimit);
		this->pNoLimit->SetShortcut(KEY_F, KEYMOD_CTRL);
		pView->AddSeparator();
		pView->Add("Back to the &start", this, &MainForm::OnRestart);
		pView->Opening.Add(this, &MainForm::OnOpening);
		this->bOneCpu = false;
		this->bNoLimit = false;

		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&About " TOS_APP_NAME, this, &MainForm::OnAbout);

		this->SetMainMenu(&this->Bar);
		this->SetStatusBar(&this->Status);
		this->Status.SetText("Click to look around. W A S D walk.");
		this->iFramesPanel = this->Status.AddPanel(88);
		this->iTrianglesPanel = this->Status.AddPanel(130);

		const Rect rContent = this->ContentRect();
		this->View.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, rContent.iHeight);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Add(&this->View);
		this->View.Focus();
		this->View.Start();

		this->Second.Tick.Add(this, &MainForm::OnSecond);
		this->Second.Start();
	}

private:
	void OnOpening(Component *pSender)
	{
		this->pTurning->SetChecked(this->View.bTurning);
		this->pOneCpu->SetChecked(this->bOneCpu);
		this->pNoLimit->SetChecked(this->bNoLimit);
	}

	void OnTurning(Component *pSender) { this->View.bTurning = !this->View.bTurning; }
	void OnRestart(Component *pSender) { this->View.Restart(); }

	void OnOneCpu(Component *pSender)
	{
		this->bOneCpu = !this->bOneCpu;
		this->View.Scene.Workers()->SetThreads(this->bOneCpu ? 1 : 0);
	}

	void OnNoLimit(Component *pSender)
	{
		this->bNoLimit = !this->bNoLimit;
		this->View.SetFrameRate(this->bNoLimit ? 0 : 60);
	}

	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	void OnSecond(Component *pSender)
	{
		char sText[32];
		snprintf(sText, sizeof(sText), "%d fps", this->View.FramesPerSecond());
		this->Status.SetPanelText(this->iFramesPanel, sText);
		snprintf(sText, sizeof(sText), "%d triangles", this->View.Scene.TriangleCount());
		this->Status.SetPanelText(this->iTrianglesPanel, sText);
	}

	SceneView View;
	MainMenu Bar;
	StatusBar Status;
	Timer Second;
	MenuItem *pTurning;
	MenuItem *pOneCpu;
	MenuItem *pNoLimit;
	bool bOneCpu;
	bool bNoLimit;
	int iFramesPanel;
	int iTrianglesPanel;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	MainForm Main;
	return Application::Run(&Main);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
