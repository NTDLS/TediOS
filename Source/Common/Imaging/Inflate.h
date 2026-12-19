////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_INFLATE_H_
#define _IMAGING_INFLATE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Inflate: unpacks data that was compressed with deflate (RFC 1951), and the zlib format around it (RFC 1950) that
        PNG uses. The output does not grow: give it as much room as the result can need, which is usually known, like
        the size of the pixels of a picture.

            uint uWritten;
            if(ZlibInflate(pPacked, uPackedSize, pOut, uOutSize, &uWritten) != INFLATE_OK) ...

    It needs no more than about 6 KB of the heap while it works, and nothing afterwards.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INFLATE_OK			0
#define INFLATE_DAMAGED		1	//Not deflate data, or a checksum that does not match.
#define INFLATE_TOO_SMALL	2	//The result needs more room than uOutSize.
#define INFLATE_TRUNCATED	3	//The input ends before the last block does.
#define INFLATE_NO_MEMORY	4

//Raw deflate data. *pWritten is the size of the result, also when it failed (what was unpacked until then).
uint Inflate(const byte *pIn, uint uInSize, byte *pOut, uint uOutSize, uint *pWritten);

//Deflate data in the zlib format: a header of 2 bytes, the data, and the Adler-32 of the result, which is checked.
uint ZlibInflate(const byte *pIn, uint uInSize, byte *pOut, uint uOutSize, uint *pWritten);

//The checksum of the zlib format. Start with 1, and pass the result again to go on with more data.
uint Adler32(uint uAdler, const byte *pData, uint uSize);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
