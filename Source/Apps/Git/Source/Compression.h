//LINE
#ifndef _GIT_COMPRESSION_H_
#define _GIT_COMPRESSION_H_
//LINE
/*
    Everything in a repository is compressed with zlib: Compress() and Decompress() for something that is all in the memory. PackFile.cpp
        uses zlib itself, because it only learns where an object ends by decompressing it.
*/
//LINE

#include "GitCommon.h"

#ifndef Z_SOLO
#define Z_SOLO
#endif
#include "../../../Common/Zlib/zlib.h"

//LINE

voidpf AllocateForZlib(voidpf pUser, uInt uCount, uInt uSize);
void FreeForZlib(voidpf pUser, voidpf pAddress);

void Compress(const void *pData, size_t uBytes, ByteBuffer *pOut);		//Adds to pOut.
bool Decompress(const void *pData, size_t uBytes, ByteBuffer *pOut);	//False if it is damaged.

//LINE
#endif
