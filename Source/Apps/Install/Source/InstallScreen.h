////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _INSTALLSCREEN_H_
#define _INSTALLSCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The full screen of the installer, in text mode, white on blue: the choice to install or to run TediOS from the CD or the
        USB stick, the choice of the disk, the confirmation, the progress and the end with the choice to restart.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"

#include "../../../Common/DiskTools/PhysicalDisks.h"
#include "../../../Common/TextUI/TextScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class InstallScreen : public TextScreen {
public:
	InstallScreen(void);

	//Shows the screen until the user leaves. When the user restarts, Reboot() is called and this does not return.
	void Run(void);

	//Called while formatting and copying, through the functions of the callbacks.
	void OnFormat(float fPercent);
	void OnCopy(uint uPercent, const char *sWhat);

private:
	uint ChooseDisk(PHYSICALDISK *pOut);
	bool Confirm(const PHYSICALDISK *pDisk);
	bool Install(PHYSICALDISK *pDisk);
	void Finish(char cDisk);
	void DrawStatus(const char *sText);
	void ShowMessage(const char *sTitle, const char *sText);
	void Leave(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
