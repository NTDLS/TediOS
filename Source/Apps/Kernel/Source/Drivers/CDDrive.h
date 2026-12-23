////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CDDRIVE_H_
#define _CDDRIVE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CD and DVD drive driver (ATAPI). Finds the first drive on the two IDE controllers, and reads its sectors with
        programmed I/O like ATADisks. If there is none, it uses the first SATA drive, see AHCI.h, or else the first one of Hyper-V, see SyntheticDisks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CD_SECTOR_SIZE		2048

enum CDSTATUS {
	CD_READY = 0,
	CD_NO_DISC,
	CD_FAILED
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CDDrive {
public:
	bool Initialize(BootStatusMsg bootStatusMsg);	//Returns false if there is no drive.
	bool IsPresent(void);

	CDSTATUS Check(void);	//Is there a disc? Waits while the drive is still starting.
	CDSTATUS Read(uint uSector, uint uCount, void *pOut);

	//The disc could have been replaced since the last call of ClearChanged().
	bool HasChanged(void);
	void ClearChanged(void);

private:
	bool Identify(ushort uChannel, ushort uDisk);
	bool Select(void);
	bool Wait(uchar uMask);
	bool SendPacket(const byte *pPacket, void *pOut, uint uBytes);
	bool TakeEvent(void);
	CDSTATUS Execute(const byte *pPacket, void *pOut, uint uBytes);

	bool bPresent;
	bool bChanged;
	bool bSata;		//It is on uPort of AHCI.
	bool bSynthetic;	//It is the one of SyntheticDisks. If it is neither, it has the last two.
	uint uPort;
	ushort uBase;	//First port of the controller.
	uchar uDevice;	//The first or second drive of the controller.
};

extern CDDrive *CD;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
