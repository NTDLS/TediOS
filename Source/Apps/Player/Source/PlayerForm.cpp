////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PLAYER_PLAYERFORM_CPP_
#define _PLAYER_PLAYERFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PlayerForm, see PlayerForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"

#include "PlayerForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORM_WIDTH			440
#define MARGIN				12
#define TICK_TIME			50		//Milliseconds.
#define BUFFER_TIME			1000
#define FRAMES_AT_ONCE		2048
#define TIME_WIDTH			96
#define STEP_FRAMES			(SOUND_RATE / 10)	//A step of the slider.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PlayerForm::PlayerForm(void)
{
	this->sPath[0] = '\0';
	this->bLoaded = false;
	this->bPlaying = false;
	this->SetText(TOS_APP_NAME);
	this->SetBorderStyle(FORMBORDER_FIXED);
	this->SetCanMaximize(false);

	ContextMenu *pFile = this->Menu.Add("&File");
	pFile->Add("&Open...", this, &PlayerForm::OnOpen)->SetShortcut(KEY_O, KEYMOD_CTRL);
	pFile->AddSeparator();
	pFile->Add("&Previous file", this, &PlayerForm::OnPrevious)->SetShortcut(KEY_P, KEYMOD_CTRL);
	pFile->Add("&Next file", this, &PlayerForm::OnNext)->SetShortcut(KEY_N, KEYMOD_CTRL);
	pFile->AddSeparator();
	pFile->Add("E&xit", this, &PlayerForm::OnExit);
	ContextMenu *pHelp = this->Menu.Add("&Help");
	pHelp->Add("&About " TOS_APP_NAME, this, &PlayerForm::OnAbout);
	this->SetMainMenu(&this->Menu);
	this->SetStatusBar(&this->Status);

	this->Tools.Add("Open", "Open a file (Ctrl+O)", this, &PlayerForm::OnOpen);
	this->Tools.AddSeparator();
	this->pPlayButton = this->Tools.Add("ButtonPlay", "Play (Space)", this, &PlayerForm::OnPlayPause);
	this->pPauseButton = this->Tools.Add("ButtonPause", "Pause (Space)", this, &PlayerForm::OnPlayPause);
	this->pStopButton = this->Tools.Add("Stop", "Stop, and back to the start", this, &PlayerForm::OnStop);
	this->Tools.AddSeparator();
	this->Tools.Add("ButtonBack", "The previous file of the directory (Ctrl+P)", this, &PlayerForm::OnPrevious);
	this->Tools.Add("ButtonNext", "The next file of the directory (Ctrl+N)", this, &PlayerForm::OnNext);
	this->Tools.HintChanged.Add(this, &PlayerForm::OnHint);

	const int iLine = Painter::LineHeight();
	this->SetClientSize(FORM_WIDTH, 300);
	const Rect rBefore = this->ContentRect();
	this->SetClientSize(FORM_WIDTH, 300 - rBefore.iHeight + TOOLBAR_DEFAULT_HEIGHT + 2 * iLine + 2 * 24 + 5 * MARGIN);
	const Rect rContent = this->ContentRect();
	int iY = rContent.iY;
	this->Tools.SetBounds(rContent.iX, iY, rContent.iWidth, TOOLBAR_DEFAULT_HEIGHT);
	iY += TOOLBAR_DEFAULT_HEIGHT + MARGIN;
	this->Name.SetAutoSize(false);
	this->Name.SetBounds(MARGIN, iY, FORM_WIDTH - 2 * MARGIN, iLine);
	this->Name.SetText("Ctrl+O opens a WAV file.");
	iY += iLine + MARGIN / 2;
	this->Details.SetAutoSize(false);
	this->Details.SetForeColor(COLOR_GRAY_TEXT);
	this->Details.SetBounds(MARGIN, iY, FORM_WIDTH - 2 * MARGIN, iLine);
	iY += iLine + MARGIN;
	this->Place.SetBounds(MARGIN - 4, iY, FORM_WIDTH - 2 * MARGIN - TIME_WIDTH, 24);
	this->Place.SetSteps(50, 300);
	this->Place.SetEnabled(false);
	this->Place.Changed.Add(this, &PlayerForm::OnPlaceChanged);
	this->Place.Chosen.Add(this, &PlayerForm::OnPlaceChosen);
	this->Time.SetAutoSize(false);
	this->Time.SetTextAlign(TEXTALIGN_RIGHT);
	this->Time.SetBounds(FORM_WIDTH - MARGIN - TIME_WIDTH, iY + (24 - iLine) / 2, TIME_WIDTH, iLine);
	iY += 24 + MARGIN;
	this->VolumeName.SetText("Volume:");
	this->VolumeName.SetLocation(MARGIN, iY + (24 - iLine) / 2);
	this->Volume.SetBounds(MARGIN + this->VolumeName.Width() + MARGIN, iY, 140, 24);
	this->Volume.SetSteps(5, 20);
	this->Volume.SetValue(SOUND_MAX_VOLUME);
	this->Volume.Changed.Add(this, &PlayerForm::OnVolume);

	this->Add(&this->Tools);
	this->Add(&this->Name);
	this->Add(&this->Details);
	this->Add(&this->Place);
	this->Add(&this->Time);
	this->Add(&this->VolumeName);
	this->Add(&this->Volume);
	this->Ticker.SetInterval(TICK_TIME);
	this->Ticker.Tick.Add(this, &PlayerForm::OnTick);
	this->Display();
}

void PlayerForm::Start(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(sPath[0] && FullPath(sPath, sFull))
	{
		this->Load(sFull);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsSoundName(const char *sName)
{
	const int iDot = LastIndexOf(sName, '.');
	return iDot >= 0 && strcmpi(sName + iDot, ".wav") == 0;
}

//A file that can not be played is still the current one: Next and Previous go on from there.
void PlayerForm::Load(const char *sPath)
{
	this->Stop();
	if(sPath != this->sPath)
	{
		strcpy(this->sPath, sPath);
	}
	const char *sName = sPath + LastIndexOf(sPath, '\\') + 1;
	this->bLoaded = this->Wave.Open(sPath);
	char sText[APPLICATION_MAX_PATH + 16];
	snprintf(sText, sizeof(sText), "%s - %s", sName, TOS_APP_NAME);
	this->SetText(sText);
	this->Name.SetText(sName);
	if(this->bLoaded)
	{
		snprintf(sText, sizeof(sText), "%u Hz, %u bits, %s", this->Wave.Rate(), this->Wave.Bits(), (this->Wave.Channels() == 1) ? "mono" :
			(this->Wave.Channels() == 2) ? "stereo" : "more than two channels");
	}
	this->Details.SetText(this->bLoaded ? sText : this->Wave.ErrorText());
	this->Place.SetEnabled(this->bLoaded);
	this->Place.SetRange(0, this->bLoaded ? (int)(this->Wave.Frames() / STEP_FRAMES) : 0);
	this->Play();
}

bool PlayerForm::LoadOther(int iStep, bool bAround)
{
	char sOther[APPLICATION_MAX_PATH];
	if(!this->sPath[0] || !FileSystem::OtherFile(this->sPath, IsSoundName, iStep, sOther) || (!bAround && strcmpi(sOther, this->sPath) * iStep <= 0))
	{
		return false;
	}
	this->Load(sOther);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PlayerForm::Play(void)
{
	if(this->bLoaded && !this->bPlaying)
	{
		if(!this->Stream.IsOpen() && !this->Stream.Open(BUFFER_TIME))
		{
			this->Details.SetText("There are too many sounds already.");
			return;
		}
		if(this->Position() >= this->Wave.Frames())
		{
			this->SeekTo(0);
		}
		this->Stream.SetVolume((uint)this->Volume.Value());
		this->Stream.Pause(false);
		this->bPlaying = true;
		this->Ticker.Start();
		this->OnTick(this);
	}
	this->Display();
}

void PlayerForm::Pause(void)
{
	this->Stream.Pause(true);
	this->bPlaying = false;
	this->Ticker.Stop();
	this->Display();
}

void PlayerForm::Stop(void)
{
	this->Stream.Close();
	this->bPlaying = false;
	this->Ticker.Stop();
	if(this->bLoaded)
	{
		this->Wave.Seek(0);
	}
	this->Display();
}

uint PlayerForm::Position(void)
{
	const uint uRead = this->bLoaded ? this->Wave.Position() : 0;
	const uint uPending = this->Stream.IsOpen() ? this->Stream.Pending() : 0;
	return (uPending < uRead) ? uRead - uPending : 0;
}

void PlayerForm::SeekTo(uint uFrame)
{
	if(this->Stream.IsOpen())
	{
		this->Stream.Clear();
	}
	this->Wave.Seek((uFrame < this->Wave.Frames()) ? uFrame : this->Wave.Frames());
}

//Fills the stream again. At the end of the file, when all of it was heard, the next one starts.
void PlayerForm::OnTick(Component *pSender)
{
	uint uRoom = SOUND_FRAMES(BUFFER_TIME);
	const uint uPending = this->Stream.Pending();
	uRoom -= (uPending < uRoom) ? uPending : uRoom;
	bool bEnd = false;
	while(uRoom > 0 && !bEnd)
	{
		const uint uRead = this->Wave.Read(this->Samples, (uRoom < FRAMES_AT_ONCE) ? uRoom : FRAMES_AT_ONCE);
		bEnd = uRead == 0;
		uRoom -= uRead;
		(void)this->Stream.TryWrite(this->Samples, uRead); //There is room.
	}
	if(bEnd && uPending == 0 && !this->Place.IsDragging())
	{
		this->Stop();
		while(this->LoadOther(1, false) && !this->bLoaded) { } //Those that can not be played are left out.
		return;
	}
	this->Display();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void AddTime(char *sOut, uint uSize, uint uFrames)
{
	const uint uSeconds = uFrames / SOUND_RATE;
	const uint uUsed = strlen(sOut);
	snprintf(sOut + uUsed, uSize - uUsed, "%u:%02u", uSeconds / 60, uSeconds % 60);
}

void PlayerForm::Display(void)
{
	const bool bDragging = this->Place.IsDragging();
	const uint uPosition = bDragging ? (uint)this->Place.Value() * STEP_FRAMES : this->Position();
	if(!bDragging)
	{
		this->Place.SetValue((int)(uPosition / STEP_FRAMES));
	}
	char sText[48] = "";
	if(this->bLoaded)
	{
		AddTime(sText, sizeof(sText), uPosition);
		strcat(sText, " / ");
		AddTime(sText, sizeof(sText), this->Wave.Frames());
	}
	this->Time.SetText(sText);
	this->pPlayButton->SetEnabled(this->bLoaded && !this->bPlaying);
	this->pPauseButton->SetEnabled(this->bPlaying);
	this->pStopButton->SetEnabled(this->bPlaying || uPosition > 0);
}

void PlayerForm::OnPlaceChanged(Component *pSender)
{
	if(this->Place.IsDragging())
	{
		this->Display(); //The time only. OnPlaceChosen() goes there.
	}
}

void PlayerForm::OnPlaceChosen(Component *pSender)
{
	if(this->bLoaded)
	{
		this->SeekTo((uint)this->Place.Value() * STEP_FRAMES);
		this->Display();
	}
}

void PlayerForm::OnVolume(Component *pSender)
{
	if(this->Stream.IsOpen())
	{
		this->Stream.SetVolume((uint)this->Volume.Value());
	}
}

void PlayerForm::OnHint(Component *pSender)
{
	this->Status.SetText(this->Tools.Hint());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PlayerForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_SPACE && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
	{
		this->OnPlayPause(this);
		return true;
	}
	return Form::OnKeyDown(pKey);
}

void PlayerForm::OnPlayPause(Component *pSender)
{
	if(this->bPlaying)
	{
		this->Pause();
	}
	else{
		this->Play();
	}
}

void PlayerForm::OnStop(Component *pSender)
{
	this->Stop();
}

void PlayerForm::OnPrevious(Component *pSender)
{
	(void)this->LoadOther(-1, true);
}

void PlayerForm::OnNext(Component *pSender)
{
	(void)this->LoadOther(1, true);
}

void PlayerForm::OnOpen(Component *pSender)
{
	OpenFileDialog Dialog;
	if(this->sPath[0])
	{
		char sDirectory[APPLICATION_MAX_PATH];
		strcpy(sDirectory, this->sPath);
		sDirectory[LastIndexOf(sDirectory, '\\') + 1] = '\0';
		Dialog.SetDirectory(sDirectory);
	}
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		this->Load(Dialog.FileName());
	}
}

void PlayerForm::OnExit(Component *pSender)
{
	this->Close();
}

void PlayerForm::OnAbout(Component *pSender)
{
	char sText[255];
	snprintf(sText, sizeof(sText), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	MessageBox::Show(this, sText, "About " TOS_APP_NAME, MB_OK, ICON_INFORMATION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
