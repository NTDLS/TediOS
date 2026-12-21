////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IOCACHE_ENTRY_CPP_
#define _IOCACHE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Displays and sets the write cache of the disks, see Documentation/Kernel/DiskCache.md.

        IOCACHE                     Displays the settings, and how much the cache has done since TediOS started.
        IOCACHE /RELOAD             Uses C:\System\IOCache.yaml again, after changing it.
        IOCACHE /ON  or  /OFF       Turns it on or off until TediOS starts again. /OFF writes what it has first.
        IOCACHE /SYNC [drive]       Writes what it has of a disk, or of all of them, to the disks now.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/IOCacheSettings.h"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An amount of bytes as KB, MB or GB, whichever is short.
static const char *BytesText(ui64 uBytes, char *sOut, uint uMaxSize)
{
	if(uBytes >= 10ull * 1024 * 1024 * 1024)
	{
		snprintf(sOut, uMaxSize, "%llu GB", uBytes >> 30);
	}
	else if(uBytes >= 10ull * 1024 * 1024)
	{
		snprintf(sOut, uMaxSize, "%llu MB", uBytes >> 20);
	}
	else{
		snprintf(sOut, uMaxSize, "%llu KB", uBytes >> 10);
	}
	return sOut;
}

static int Show(void)
{
	SYSIOCACHEINFO Info;
	FileSystem::GetCache(&Info);
	char sAmount[24];
	printf("\nWrite cache of the disks: %s\n", Info.Settings.bEnabled ? "on" : "off");
	printf("   Memory  . . . . . : %u MB, %u pieces of %u KB\n", Info.Settings.uMegabytes, Info.uPieces, IOCACHE_PIECE / 1024);
	if(Info.Settings.uFlushAfter)
	{
		printf("   Written after . . : %u.%03u s at the latest\n", Info.Settings.uFlushAfter / 1000, Info.Settings.uFlushAfter % 1000);
	}
	else{
		printf("   Written after . . : a sync, or when it is full\n");
	}
	printf("   Not cached  . . . : %s\n", Info.Settings.sExclude[0] ? Info.Settings.sExclude : "(nothing excluded)");
	printf("   In use now  . . . : %u pieces, %u of them not on the disk yet\n", Info.uUsed, Info.uChanged);
	printf("   Written to it . . : %s\n", BytesText(Info.uWritten, sAmount, sizeof(sAmount)));
	printf("   Written by it . . : %s in %u flushes\n", BytesText(Info.uFlushed, sAmount, sizeof(sAmount)), Info.uFlushes);
	printf("   Read from it  . . : %s\n", BytesText(Info.uReadFromCache, sAmount, sizeof(sAmount)));
	if(Info.uErrors)
	{
		printf("   Errors  . . . . . : %u writes to a disk failed, what they had stays in the cache\n", Info.uErrors);
	}
	return 0;
}

//Reads System\IOCache.yaml. False after displaying what is wrong in it. Without the file: the defaults.
static bool ReadSettings(IOCACHEFILE *pOut)
{
	memset(pOut, 0, sizeof(IOCACHEFILE));
	DefaultIOCacheSettings(&pOut->Settings);
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(IOCACHE_SETTINGS_FILE, &Info))
	{
		return true;
	}
	static char sText[IOCACHE_SETTINGS_SIZE + 4];
	memset(sText, 0, sizeof(sText));
	File Settings(IOCACHE_SETTINGS_FILE, FILE_READ);
	if(Info.uSize > IOCACHE_SETTINGS_SIZE || !Settings.IsOpen() || Settings.Read(sText, (uint)Info.uSize) != Info.uSize)
	{
		printf("%s could not be read.\n", IOCACHE_SETTINGS_FILE);
		return false;
	}
	if(!ParseIOCacheSettings(sText, pOut))
	{
		printf("%s, line %u: %s.\n", IOCACHE_SETTINGS_FILE, pOut->uErrorLine, pOut->sError);
		return false;
	}
	return true;
}

static int Apply(const SYSIOCACHESETTINGS *pSettings)
{
	if(!FileSystem::SetCache(pSettings))
	{
		printf("The cache could not be changed: %s.\n", FileSystem::LastErrorText());
		return 1;
	}
	return Show();
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sCommand[16], sDrive[APPLICATION_MAX_PATH];
	if(!NextArgument(&sArguments, sCommand, sizeof(sCommand)))
	{
		return Show();
	}
	SYSIOCACHEINFO Info;
	FileSystem::GetCache(&Info);
	if(!strcmpi(sCommand, "/RELOAD"))
	{
		IOCACHEFILE File;
		return ReadSettings(&File) ? Apply(&File.Settings) : 1;
	}
	if(!strcmpi(sCommand, "/ON") || !strcmpi(sCommand, "/OFF"))
	{
		Info.Settings.bEnabled = !strcmpi(sCommand, "/ON");
		return Apply(&Info.Settings);
	}
	if(!strcmpi(sCommand, "/SYNC"))
	{
		const bool bDrive = NextArgument(&sArguments, sDrive, sizeof(sDrive));
		if(!FileSystem::Sync(bDrive ? sDrive : NULL))
		{
			printf("Not everything could be written: %s.\n", FileSystem::LastErrorText());
			return 1;
		}
		printf("Everything that was written to %s is on the disk.\n", bDrive ? sDrive : "the disks");
		return 0;
	}
	printf("IOCACHE [/RELOAD | /ON | /OFF | /SYNC [drive]]\n");
	return 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
