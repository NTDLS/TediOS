////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_ICONS_H_
#define _IMAGING_ICONS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Icons: the pictures that come with TediOS, in the directory System\Icons, by name and size. Each one is there in
        ICONS_SMALL and ICONS_LARGE pixels, as files like Folder_16.png and Folder_32.png. The directory Icons of the source
        has them all; the build puts them on the CD and the USB stick, and install copies them.
    An icon in a directory of System\Icons has that in its name: "Taskbar\\TaskButton" with 24 is Taskbar\TaskButton_24.png.

            const Image *pIcon = Icons::Get("Directory", ICONS_LARGE);
            if(pIcon)
            {
                pPainter->DrawImage(10, 10, pIcon);
            }

    Each icon is read once, the first time that it is asked for, and kept until the process exits: all callers get the
        same Image, which they must not change or delete. A name that is not there gives NULL every time, without
        reading the disk again. It can be called from any thread.
    The directory is System\Icons next to the directory of the application, like D:\System\Icons for D:\Apps\EXPLORE.BXE.
        Otherwise it is the first of C:, the CD and the boot disk that has one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Image.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ICONS_SMALL				16
#define ICONS_LARGE				32
#define ICONS_MAX_NAME			64		//Including the terminating null: letters, digits, "_", and "\" after a directory.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Icons {
	const Image *Get(const char *sName, int iSize = ICONS_SMALL);	//NULL if there is no such icon, or no directory.
	const char *Directory(void);									//Like "D:\System\Icons", NULL if there is none.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
