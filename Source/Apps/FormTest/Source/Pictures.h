////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMTEST_PICTURES_H_
#define _FORMTEST_PICTURES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The third test form of FORMTEST: the Picture control and the Imaging library. Open... (or a path after formtest)
        loads a PNG into the large picture, and the size mode, border, enabled state and background can be changed to
        see how it is drawn and blended. On the right, one Image that is made in code, with soft transparent edges, is
        shared by three pictures of different sizes. What happens is printed, for the serial log.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ORB_SIZE		64

class PicturesForm : public Form {
public:
	PicturesForm(void)
	{
		this->SetText("Pictures");
		this->SetClientSize(640, 460);
		this->SetMinimumSize(480, 320);

		this->Status.SetText("Open a PNG picture.");
		this->SetStatusBar(&this->Status);

		const Rect rContent = this->ContentRect();
		const int iTop = rContent.iY + 8;
		this->Open.SetText("&Open...");
		this->Open.SetBounds(12, iTop, 90, 26);
		this->Open.Click.Add(this, &PicturesForm::OnOpen);
		this->Mode.SetBounds(110, iTop + 1, 120, 24);
		this->Mode.Add("Normal");
		this->Mode.Add("Center");
		this->Mode.Add("Stretch");
		this->Mode.Add("Zoom");
		this->Mode.Add("Auto size");
		this->Mode.SetSelectedIndex(PICTURE_ZOOM);
		this->Mode.SelectedIndexChanged.Add(this, &PicturesForm::OnMode);
		this->Back.SetBounds(238, iTop + 1, 120, 24);
		this->Back.Add("Form color");
		this->Back.Add("White");
		this->Back.Add("Dark");
		this->Back.SetSelectedIndex(0);
		this->Back.SelectedIndexChanged.Add(this, &PicturesForm::OnBack);
		this->ShowBorder.SetText("Border");
		this->ShowBorder.SetChecked(true);
		this->ShowBorder.SetLocation(372, iTop + 4);
		this->ShowBorder.CheckedChanged.Add(this, &PicturesForm::OnBorder);
		this->Enable.SetText("Enabled");
		this->Enable.SetChecked(true);
		this->Enable.SetLocation(460, iTop + 4);
		this->Enable.CheckedChanged.Add(this, &PicturesForm::OnEnable);

		const int iPictureTop = iTop + 36;
		this->Large.SetBounds(12, iPictureTop, rContent.iWidth - 112, rContent.Bottom() - iPictureTop - 12);
		this->Large.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Large.SetSizeMode(PICTURE_ZOOM);
		this->Large.SetBorder(true);

		//One image, made here, in three pictures: as it is, half, and a quarter of its size.
		this->MakeOrb();
		const int iRight = rContent.iWidth - 88;
		this->Orbs[0].SetBounds(iRight, iPictureTop, ORB_SIZE + 12, ORB_SIZE + 12);
		this->Orbs[0].SetSizeMode(PICTURE_CENTER);
		this->Orbs[1].SetBounds(iRight + 22, iPictureTop + 88, ORB_SIZE / 2, ORB_SIZE / 2);
		this->Orbs[1].SetSizeMode(PICTURE_ZOOM);
		this->Orbs[2].SetBounds(iRight + 30, iPictureTop + 132, ORB_SIZE / 4, ORB_SIZE / 4);
		this->Orbs[2].SetSizeMode(PICTURE_STRETCH);
		for(int iOrb = 0; iOrb < 3; iOrb++)
		{
			this->Orbs[iOrb].SetImage(&this->Orb);
			this->Orbs[iOrb].SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
			this->Add(&this->Orbs[iOrb]);
		}

		this->Add(&this->Open);
		this->Add(&this->Mode);
		this->Add(&this->Back);
		this->Add(&this->ShowBorder);
		this->Add(&this->Enable);
		this->Add(&this->Large);
	}

	//Loads a file into the large picture, and says how it went.
	void LoadFile(const char *sPath)
	{
		const uint uStart = GetTickCount();
		const bool bLoaded = this->Large.Load(sPath);
		const uint uTime = GetTickCount() - uStart;
		char sText[APPLICATION_MAX_PATH + 80];
		if(bLoaded)
		{
			snprintf(sText, sizeof(sText), "%s: %d x %d, loaded in %u ms", sPath,
				this->Large.GetImage()->Width(), this->Large.GetImage()->Height(), uTime);
		}
		else
		{
			snprintf(sText, sizeof(sText), "%s: %s", sPath, this->Large.LoadErrorText());
		}
		this->Status.SetText(sText);
		printf("FormTest %u: picture %s\n", GetProcessId(), sText);
	}

private:
	//A blue ball with a light spot, opaque in the middle and fading out at the edge, so that it displays the blending.
	void MakeOrb(void)
	{
		this->Orb.Create(ORB_SIZE, ORB_SIZE);
		const int iCenter = ORB_SIZE / 2;
		for(int iY = 0; iY < ORB_SIZE; iY++)
		{
			for(int iX = 0; iX < ORB_SIZE; iX++)
			{
				const int iDistance = (iX - iCenter) * (iX - iCenter) + (iY - iCenter) * (iY - iCenter);
				const int iRadius = iCenter * iCenter;
				if(iDistance >= iRadius)
				{
					continue;
				}
				const int iAlpha = (iDistance < iRadius / 2) ? 255 : 255 * 2 * (iRadius - iDistance) / iRadius;
				const int iLight = (iX - iCenter / 2) * (iX - iCenter / 2) + (iY - iCenter / 2) * (iY - iCenter / 2);
				const int iShine = (iLight < iRadius / 4) ? 200 - (iLight * 800 / iRadius) : 0;
				const int iRed = 20 + iShine;
				const int iGreen = 90 + iShine;
				const int iBlue = 200 + iShine / 4;
				this->Orb.SetPixel(iX, iY, ARGB(iAlpha, (iRed > 255) ? 255 : iRed, (iGreen > 255) ? 255 : iGreen,
					(iBlue > 255) ? 255 : iBlue));
			}
		}
	}

	void OnOpen(Component *pSender)
	{
		OpenFileDialog Dialog;
		if(Dialog.ShowDialog(this) == DIALOG_OK)
		{
			this->LoadFile(Dialog.FileName());
		}
	}

	void OnMode(Component *pSender)
	{
		this->Large.SetSizeMode((uint)this->Mode.SelectedIndex());
		printf("FormTest %u: picture mode %d\n", GetProcessId(), this->Mode.SelectedIndex());
	}

	void OnBack(Component *pSender)
	{
		const uint uColors[3] = {COLOR_PARENT, COLOR_CONTENT, RGB(40, 40, 48)};
		for(int iOrb = 0; iOrb < 3; iOrb++)
		{
			this->Orbs[iOrb].SetBackColor(uColors[this->Back.SelectedIndex()]);
		}
		this->Large.SetBackColor(uColors[this->Back.SelectedIndex()]);
	}

	void OnBorder(Component *pSender)
	{
		this->Large.SetBorder(this->ShowBorder.Checked());
	}

	void OnEnable(Component *pSender)
	{
		this->Large.SetEnabled(this->Enable.Checked());
		for(int iOrb = 0; iOrb < 3; iOrb++)
		{
			this->Orbs[iOrb].SetEnabled(this->Enable.Checked());
		}
	}

	StatusBar Status;
	Button Open;
	ComboBox Mode;
	ComboBox Back;
	CheckBox ShowBorder;
	CheckBox Enable;
	Picture Large;
	Image Orb;
	Picture Orbs[3];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
