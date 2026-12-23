////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYNTHETICDISKS_H_
#define _SYNTHETICDISKS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The disks and CD drives on the SCSI controllers of Hyper-V, see SyntheticDisks.cpp. For ATADisks, which has a channel for each disk, and for CDDrive.
        Transfer(), Finish() and Packet() with gStorageLock.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SYNTHETIC_DISKS		16		//Over all controllers.

namespace SyntheticDisks {
	//Until the disks that are there at the start are known to ATADisks. Returns how many there are. After VMBus::Initialize().
	uint WaitForDisks(void);

	//Any number of sectors. Reads to pOut, or writes from pIn, or writes zeros if both are NULL.
	bool Transfer(uint uDisk, uint uSector, uint uCount, byte *pOut, const byte *pIn);
	bool Finish(uint uDisk);		//It writes what it has in its own cache.

	bool HasCDDrive(void);			//The first one is used.
	//A packet of 12 bytes for the CD drive, and uBytes that it sends back.
	bool Packet(const byte *pPacket, void *pOut, uint uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
