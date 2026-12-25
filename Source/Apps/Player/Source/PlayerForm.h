////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PLAYER_PLAYERFORM_H_
#define _PLAYER_PLAYERFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The window of Player: a tool bar, what is played, and a slider for the place in it. At the end of a file it goes on with the next one of
        the directory.

    A timer keeps a second of sound in the stream, so nothing else has to wait and a busy moment is not heard.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Sound/WaveFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PlayerForm : public Form {
public:
	PlayerForm(void);
	void Start(const char *sPath);		//"" for none.

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void Load(const char *sPath);		//A complete path. Plays it.
	bool LoadOther(int iStep, bool bAround);	//The next file (1) or the one before (-1). False if there is none.
	void Play(void);
	void Pause(void);
	void Stop(void);					//And back to the start.
	uint Position(void);				//The frame that is heard now.
	void SeekTo(uint uFrame);
	void Display(void);					//Where it is.

	void OnOpen(Component *pSender);
	void OnPlayPause(Component *pSender);
	void OnStop(Component *pSender);
	void OnPrevious(Component *pSender);
	void OnNext(Component *pSender);
	void OnExit(Component *pSender);
	void OnAbout(Component *pSender);
	void OnTick(Component *pSender);
	void OnPlaceChanged(Component *pSender);
	void OnPlaceChosen(Component *pSender);
	void OnVolume(Component *pSender);
	void OnHint(Component *pSender);

	MainMenu Menu;
	ToolBar Tools;
	ToolBarButton *pPlayButton;
	ToolBarButton *pPauseButton;
	ToolBarButton *pStopButton;
	Label Name;
	Label Details;
	Slider Place;						//In tenths of a second.
	Label Time;
	Label VolumeName;
	Slider Volume;						//Only of this application.
	StatusBar Status;
	Timer Ticker;

	WaveFile Wave;
	SoundStream Stream;
	bool bLoaded;
	bool bPlaying;
	char sPath[APPLICATION_MAX_PATH];	//"" for none.
	short Samples[2048 * SOUND_CHANNELS];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
