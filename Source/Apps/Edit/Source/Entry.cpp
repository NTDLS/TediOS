////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EDIT_ENTRY_CPP_
#define _EDIT_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A text editor in the spirit of the Edit of MS-DOS.

        EDIT            Starts with a new file.
        EDIT <file>     Opens the file, or starts a new file with that name. The path can be relative.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "Editor.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static Editor gEditor; //Too large for the stack.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	//The name of the file, which can be between quotes.
	char sFile[APPLICATION_MAX_ARGUMENTS];
	strcpy(sFile, GetArguments());
	Trim(sFile);
	const int iLength = strlen(sFile);
	if(iLength >= 2 && sFile[0] == '"' && sFile[iLength - 1] == '"')
	{
		memmove(sFile, sFile + 1, iLength - 2);
		sFile[iLength - 2] = '\0';
	}

	int iWidth;
	int iHeight;
	if(!Canvas::PickMode(&iWidth, &iHeight))
	{
		printf("\nEdit needs a graphics mode of at least 640 x 480.\n");
		return 1;
	}

	if(!gEditor.Initialize(iWidth, iHeight))
	{
		printf("\nThere is not enough memory.\n");
		gEditor.Destroy();
		return 1;
	}
	if(!Graphics::Start(iWidth, iHeight))
	{
		printf("\nThe graphics mode could not be started.\n");
		gEditor.Destroy();
		return 1;
	}

	gEditor.Start(sFile);
	gEditor.Run();

	Graphics::Stop();
	gEditor.Destroy();
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
