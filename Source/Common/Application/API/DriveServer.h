////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DRIVESERVER_H_
#define _API_DRIVESERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A disk that this application provides. It gets a letter, and all other applications use its files like those of any disk. This one says what is on it:

            DriveServer Drive;
            DRIVEREQUEST Request;
            byte *pData = (byte *)malloc(DRIVE_MAX_DATA);
            if(Drive.Create("Example"))
            {
                while(Drive.Next(&Request, pData, WAIT_FOREVER))
                {
                    //Look at Request.uType, DRIVE_* in Common/SysCall.H, and then one of the two:
                    Drive.Fail(Request.uId, SFSERROR_NOT_FOUND);
                    Drive.Answer(Request.uId, uFile, uSize, pData, uBytes);
                }
            }

    Whoever uses a file waits for the answer. Answers can have any order, so slow ones do not have to hold up the others. Several threads can call Next().
    A thread that answers must not use files of its own drive: it would wait for itself.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class DriveServer {
public:
	DriveServer(void) : uId(0), cLetter(0) { }
	~DriveServer(void) { this->Remove(); }

	//The letter is the one that it gets if that is free. A hidden one is not in the list of disks, and has a digit as its letter: whoever knows a path
	//	can use it, like one from the clipboard. False if there is no letter left.
	bool Create(const char *sName, char cWantedLetter = 0, bool bReadOnly = false, bool bHidden = false);
	void Remove(void);				//Whoever waits for an answer gets SFSERROR_NO_DISK.
	bool IsCreated(void) const { return this->uId != 0; }
	char Letter(void) const { return this->cLetter; }

	bool SetSpace(ui64 uCapacity, ui64 uFree);	//What the list of disks has. It does not ask for that.

	bool Next(DRIVEREQUEST *pOut, void *pData, uint uTimeout);	//pData has DRIVE_MAX_DATA bytes. False if the time is up, or it was removed.

	//False if nobody waits for it any more. Then a file that was opened for it can be closed.
	bool Answer(uint uRequest, uint uFile = 0, ui64 uSize = 0, const void *pData = NULL, uint uBytes = 0);
	bool Fail(uint uRequest, uint uError);		//SFSERROR_*

private:
	//Not copied: two objects would remove the same drive.
	DriveServer(const DriveServer &);
	DriveServer &operator=(const DriveServer &);

	uint uId;
	char cLetter;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
