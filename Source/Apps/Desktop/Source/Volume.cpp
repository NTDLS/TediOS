////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_VOLUME_CPP_
#define _DESKTOP_VOLUME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The volume on the taskbar, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORM_WIDTH			256
#define FORM_HEIGHT			76
#define PERCENT_WIDTH		44
#define VOLUME_STEP			5
#define SPEAKER_SIZE			24

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

VolumeForm::VolumeForm(void)
{
	this->SetText("Volume");
	this->SetBorderStyle(FORMBORDER_NONE);
	this->SetLayer(WINDOW_TOPMOST);
	this->SetShowInTaskbar(false);
	this->SetSize(FORM_WIDTH, FORM_HEIGHT);

	this->Level.SetRange(0, SOUND_MAX_VOLUME);
	this->Level.SetSteps(VOLUME_STEP, 4 * VOLUME_STEP);
	this->Level.SetBounds(12, 12, FORM_WIDTH - 24 - PERCENT_WIDTH, 24);
	this->Level.Changed.Add(this, &VolumeForm::OnLevel);
	this->Percent.SetAutoSize(false);
	this->Percent.SetTextAlign(TEXTALIGN_RIGHT);
	this->Mute.SetText("Mute");
	this->Mute.SetLocation(16, 44);
	this->Mute.CheckedChanged.Add(this, &VolumeForm::OnMute);
	this->Deactivated.Add(this, &VolumeForm::OnDeactivated);

	this->Add(&this->Level);
	this->Add(&this->Percent);
	this->Add(&this->Mute);
}

//Above this place of the taskbar.
void VolumeForm::Open(int iRight, int iBottom)
{
	this->Update();
	this->SetLocation(iRight - FORM_WIDTH, iBottom - FORM_HEIGHT);
	this->Percent.SetBounds(FORM_WIDTH - 12 - PERCENT_WIDTH, 12 + (24 - Painter::LineHeight()) / 2, PERCENT_WIDTH, Painter::LineHeight());
	this->Show();
	this->Level.Focus();
}

//What it is now. Another application can change it too.
void VolumeForm::Update(void)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	if(!this->Level.IsDragging())
	{
		this->Level.SetValue((int)State.uVolume);
	}
	this->Mute.SetChecked(State.bMuted);
	char sText[16];
	snprintf(sText, sizeof(sText), "%u%%", State.uVolume);
	this->Percent.SetText(sText);
}

void VolumeForm::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_FACE);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_FRAME);
}

bool VolumeForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_ESCAPE)
	{
		this->Close();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

//Somebody who moves the slider wants to hear something.
void VolumeForm::OnLevel(Component *pSender)
{
	Sound::SetVolume((uint)this->Level.Value(), false);
	this->Update();
	this->Changed.Raise(this);
}

void VolumeForm::OnMute(Component *pSender)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	if((State.bMuted != 0) != this->Mute.Checked())
	{
		Sound::SetVolume(State.uVolume, this->Mute.Checked());
		this->Changed.Raise(this);
	}
}

void VolumeForm::OnDeactivated(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

VolumeButton::VolumeButton(void)
{
	this->uVolume = 0;
	this->bMuted = false;
	this->uSavedVolume = 0;
	this->bSavedMuted = false;
	this->SetText("Volume");
}

//As it was when it was saved.
void VolumeButton::Restore(void)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	this->uSavedVolume = State.uVolume;
	this->bSavedMuted = State.bMuted != 0;
	DesktopFiles::Volume(&this->uSavedVolume, &this->bSavedMuted);
	Sound::SetVolume(this->uSavedVolume, this->bSavedMuted);
	this->Update();
}

bool VolumeButton::Update(void)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	const bool bChanged = this->uVolume != State.uVolume || this->bMuted != (State.bMuted != 0);
	if(bChanged)
	{
		this->uVolume = State.uVolume;
		this->bMuted = State.bMuted != 0;
		this->Invalidate();
	}
	return bChanged;
}

//When it does not change any more: not for each step of the slider.
void VolumeButton::Check(void)
{
	if(!this->Update())
	{
		this->Save();
	}
}

void VolumeButton::Save(void)
{
	if(this->uVolume != this->uSavedVolume || this->bMuted != this->bSavedMuted)
	{
		(void)DesktopFiles::SaveVolume(this->uVolume, this->bMuted); //On a CD it can not be kept.
		this->uSavedVolume = this->uVolume;
		this->bSavedMuted = this->bMuted;
	}
}

bool VolumeButton::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	const int iNew = (int)this->uVolume - pMouse->iWheel * VOLUME_STEP;
	Sound::SetVolume((iNew < 0) ? 0 : (iNew > (int)SOUND_MAX_VOLUME) ? SOUND_MAX_VOLUME : (uint)iNew, this->bMuted);
	this->Update();
	this->Changed.Raise(this);
	return true;
}

//A loudspeaker, with more waves when it is louder, or a cross.
void VolumeButton::OnPaint(Painter *pPainter)
{
	this->PaintBack(pPainter);
	const int iX = (this->iWidth - SPEAKER_SIZE) / 2;
	const int iMiddle = this->iHeight / 2;
	const uint uColor = this->bMuted ? COLOR_TASKBAR_DIM : COLOR_TASKBAR_TEXT;
	pPainter->FillRect(iX + 1, iMiddle - 3, 5, 7, uColor);
	pPainter->FillTriangle(iX + 3, iMiddle, iX + 10, iMiddle - 7, iX + 10, iMiddle + 7, uColor);
	if(this->bMuted)
	{
		for(int iThick = 0; iThick < 2; iThick++)
		{
			pPainter->DrawLine(iX + 14 + iThick, iMiddle - 3, iX + 20 + iThick, iMiddle + 3, COLOR_TASKBAR_TEXT);
			pPainter->DrawLine(iX + 14 + iThick, iMiddle + 3, iX + 20 + iThick, iMiddle - 3, COLOR_TASKBAR_TEXT);
		}
		return;
	}
	const int iWaves = (int)(this->uVolume * 3 + SOUND_MAX_VOLUME - 1) / (int)SOUND_MAX_VOLUME;
	for(int iWave = 0; iWave < iWaves; iWave++)
	{
		const int iAt = iX + 13 + iWave * 3;
		const int iHalf = 2 + iWave * 2;
		pPainter->DrawLine(iAt + 1, iMiddle - iHalf + 1, iAt + 1, iMiddle + iHalf - 1, uColor);
		pPainter->DrawLine(iAt, iMiddle - iHalf, iAt, iMiddle - iHalf, uColor);
		pPainter->DrawLine(iAt, iMiddle + iHalf, iAt, iMiddle + iHalf, uColor);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
