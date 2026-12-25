////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_BULKCOMPRESSOR_H_
#define _RDPSERV_BULKCOMPRESSOR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Makes packets smaller, whatever is in them: "RDP 5.0" compression of the document MS-RDPBCGR, which is MPPC with 64 KB.

    Both sides remember the last packets. What was in one of them already, like a letter or a button that is drawn again, becomes a few bits that
        say where it was and how long it is.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Flags of a packet, "compressionFlags".
#define BULK_64K			0x01
#define BULK_COMPRESSED		0x20
#define BULK_FRONT			0x40	//It is at the start of the memory.
#define BULK_FORGET			0x80	//Everything before it.

#define BULK_MEMORY			65536
#define BULK_HASHES			16384

class BulkCompressor {
public:
	BulkCompressor(void);

	//How many bytes it made, and the flags for them. 0 if that is not less than there was: send the packet as it is then, without flags.
	uint Compress(const byte *pIn, uint uBytes, byte *pOut, uint uSize, uint *pFlags);
	void Forget(void);		//The client starts again.

private:
	uint FindMatch(uint uEnd, uint *pWhere) const;
	void Remember(void);

	byte Memory[BULK_MEMORY];
	ushort uLast[BULK_HASHES];		//Where three bytes with this hash were the last time, + 1. 0 for never.
	ushort uBefore[BULK_MEMORY];	//The same for the time before that.
	uint uAt;
	bool bForget;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
