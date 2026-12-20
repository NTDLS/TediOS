////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SURFACESCAN_H_
#define _SURFACESCAN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads every block of a disk, to find those that can not be read any more. In small steps, like DiskChecker, which must have checked
        the disk first. Blocks that are already marked as bad are left out: reading them again only takes long.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"

#include "../../../Common/DiskTools/DiskChecker.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SurfaceScan {
public:
	SurfaceScan(void);
	~SurfaceScan(void);

	bool Start(DiskChecker *pChecker);	//False if there is not enough memory.
	bool Step(void);					//False when all blocks have been read, or after an error: see Failed().
	bool Failed(void);					//There was not enough memory for the list of bad blocks.

	uint Position(void);				//Blocks that are done.
	uint Total(void);
	uint BadCount(void);				//That this scan found.
	const uint *BadBlocks(void);

private:
	bool AddBad(uint uBlock);

	DiskChecker *pChecker;
	byte *pBuffer;
	uint uBlockSize;
	uint uTotal;
	uint uPosition;

	uint *pBad;
	uint uBad;
	uint uMaxBad;
	bool bFailed;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
