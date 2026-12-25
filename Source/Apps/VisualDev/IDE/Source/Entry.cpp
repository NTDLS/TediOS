////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_ENTRY_CPP_
#define _VISUALDEV_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Visual Dev: writes, builds and runs applications for TediOS, with g++ and the SDK. vdbuild, in ..\Compiler, does the building.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"
#include "../../../../Common/Application/API.h"

#include "MainForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For the files of ApplicationBuilder that are used here: when there is no memory for a text.
void FailBuild(const char *sFormat, ...)
{
	char sReason[256];
	va_list Arguments;
	va_start(Arguments, sFormat);
	vsnprintf(sReason, sizeof(sReason), sFormat, Arguments);
	va_end(Arguments);
	printf("Visual Dev: %s\n", sReason);
	Exit(1);
	for(;;) { }
}

extern "C" int ApplicationMain(void)
{
	char sFile[APPLICATION_MAX_PATH];
	(void)GetFileArgument(sFile); //Opening it fails if it is too long.

	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	MainForm *pMain = new MainForm(); //Too large for the stack.
	(void)pMain->Show();
	pMain->Start(sFile);
	const int iResult = pMain->IsOpen() ? Application::Run(pMain) : 0;
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
