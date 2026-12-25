////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _INSTALL_ENTRY_CPP_
#define _INSTALL_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Installs TediOS on a disk, so that the PC can start from it.

        Install                    A text mode screen, white on blue. The user chooses to install or to run TediOS as it is (Exit),
                                   chooses a hard disk and confirms. The disk is formatted, TediOS is copied to it with a progress
                                   bar, and then the user can restart, or exit.
        Install /StartIfNotInstalled
                                   The same, but it ends at once when a disk has TediOS installed on it. Startup.bat of the
                                   CD and of the USB stick has this line, so that they offer to install each time. After an
                                   installation, Startup.bat of the disk has it too, and it does nothing there.
        Install C:                 Without the screen, copies TediOS to the formatted disk C:. The disk is not formatted. For a
                                   disk that has TediOS already this is an update. See Installer.h for what is copied.

    The copying is that of the DiskTools library (Installer.h), and the formatting is that of PhysicalDisks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/DiskTools/Installer.h"

#include "InstallScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define START_IF_NOT_INSTALLED	"/StartIfNotInstalled"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Prints the file that is being copied, for the command line.
static void PrintProgress(uint uPercent, const char *sWhat, void *pUserData)
{
	(void)pUserData;
	if(sWhat)
	{
		printf("%3u%%  %s\n", uPercent, sWhat);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Copies TediOS to a formatted disk, and prints how it went.
static int InstallOn(char cTarget)
{
	char sError[160];
	const char cSource = Installer::FindSource(cTarget);

	if(!cSource && Installer::HasTediOS(cTarget))
	{
		printf("\n%c: is the disk with TediOS, it can not be installed on itself. Name another disk, like Install D:\n", cTarget);
		return 1;
	}
	if(!cSource)
	{
		printf("\nThere is no other disk with TediOS. Put the TediOS CD in the drive.\n");
		return 1;
	}

	printf("\nInstalling from %c: on %c:\n", cSource, cTarget);
	if(!Installer::Install(cSource, cTarget, PrintProgress, NULL, sError, sizeof(sError)))
	{
		printf("\n%s\n", sError);
		return 1;
	}
	printf("%c: now starts TediOS.\n", cTarget);
	if(cTarget != 'C')
	{
		printf("Type \"path %c:\\%s;%%PATH%%\" to start its applications from any directory.\n", cTarget, INSTALL_APPS_DIRECTORY);
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	char sArgument[APPLICATION_MAX_PATH];
	(void)GetFileArgument(sArgument); //One that is too long is none of these.

	if(strcmpi(sArgument, START_IF_NOT_INSTALLED) == 0)
	{
		if(Installer::FindInstalled())
		{
			return 0;
		}
	}
	else if(sArgument[0])
	{
		//"C", "C:" or "C:\".
		const char cTarget = ToUpper(sArgument[0]);
		const char *sRest = sArgument + 1;
		if(*sRest == ':')
		{
			sRest++;
		}
		if(*sRest == '\\')
		{
			sRest++;
		}
		if(cTarget < 'A' || cTarget > 'Z' || *sRest)
		{
			printf("\nUse: Install, Install /StartIfNotInstalled, or a disk letter, like Install C:\n");
			return 1;
		}
		return InstallOn(cTarget);
	}

	InstallScreen Screen;
	Screen.Run();
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
