////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PHYSICALDISKS_H_
#define _PHYSICALDISKS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The hard disks of the PC, and what can be done to a disk as a whole: format it, so that it gets a drive letter, or wipe it. DiskMan,
        the Format command and an installer all use this, so that they all check the same things. It has no screen of its own, and asks
        nothing: the application must have the user confirm before it calls Format() or Wipe(), they erase everything on the disk.

            PHYSICALDISK Disks[PHYSICALDISK_MAX];
            const uint uCount = PhysicalDisks::List(Disks, PHYSICALDISK_MAX);

            char sError[128];
            if(!PhysicalDisks::Format(&Disks[0], OnProgress, NULL, sError, sizeof(sError)))
            {
                printf("%s\n", sError);
            }
            //Disks[0].cLetter is the new drive letter now.

    The disk that TediOS runs from (the drive of the application) is never formatted or wiped: bSystem is true for it, and the two
        functions fail with a text that says so. Start TediOS from the CD or another disk to erase it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../SysCall.H"
#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PHYSICALDISK_MAX	16

struct PHYSICALDISK {
	ushort uChannel;
	ushort uDisk;
	char cLetter;			//The drive letter of the file system on it, 0 if it is not formatted.
	bool bSystem;			//TediOS runs from it.
	ATADISKINFO Info;
};

class PhysicalDisks {
public:
	//Fills pOut with the hard disks, at most uMax, in the order of the controllers. Gives how many there are.
	static uint List(PHYSICALDISK *pOut, uint uMax);

	//Writes a line like "C:  255.94 MB  Virtual HD" to sOut, with "--" instead of the letter when the disk is not formatted.
	static void Describe(const PHYSICALDISK *pDisk, char *sOut, int iMaxOut);

	//Finds a disk by a drive letter, "D" or "D:", or by its number in List() counted from 1, like "2". False if there is none.
	static bool Find(const char *sName, PHYSICALDISK *pOut);

	//Erases the disk and makes it an empty TediOS disk. Calls pCallback with the percent done, if it is not NULL. False with the
	//	reason in sError: not for the disk of the system, or the disk reported an error. pDisk->cLetter is the new letter after it.
	static bool Format(PHYSICALDISK *pDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData, char *sError, uint uErrorSize);

	//Overwrites the whole disk with zeros, which also removes the file system: the disk has no letter after it. CTRL+C stops it
	//	and Keyboard::KillCommand() stays true. False with the reason in sError.
	static bool Wipe(PHYSICALDISK *pDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData, char *sError, uint uErrorSize);

private:
	static void Refresh(PHYSICALDISK *pDisk);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
