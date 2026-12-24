////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILEMAN_ENTRY_CPP_
#define _FILEMAN_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A graphical file manager, laid out like the Explorer of Windows.

        FILEMAN             Starts on the first hard disk.
        FILEMAN <directory>    Starts in that directory, like "FILEMAN C:\Games".

    The test picture that used to be here is in VidTest.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

#include "FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static FileManager gFileManager; //Too large for the stack.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	int iWidth;
	int iHeight;
	if(!Canvas::PickMode(&iWidth, &iHeight))
	{
		printf("\nFile Manager needs a graphics mode of at least 640 x 480.\n");
		return 1;
	}

	char sDirectory[APPLICATION_MAX_PATH];
	(void)GetFileArgument(sDirectory);
	if(!gFileManager.Initialize(iWidth, iHeight, sDirectory))
	{
		printf("\nThere is not enough memory.\n");
		gFileManager.Destroy();
		return 1;
	}
	if(!Graphics::Start(iWidth, iHeight))
	{
		printf("\nThe graphics mode could not be started.\n");
		gFileManager.Destroy();
		return 1;
	}

	gFileManager.Run();

	Graphics::Stop();
	gFileManager.Destroy();
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
