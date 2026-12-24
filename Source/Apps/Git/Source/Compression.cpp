////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_COMPRESSION_CPP_
#define _GIT_COMPRESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Compression.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Compression.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PIECE	65536

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

voidpf AllocateForZlib(voidpf pUser, uInt uCount, uInt uSize)
{
	(void)pUser;
	return calloc(uCount, uSize);
}

void FreeForZlib(voidpf pUser, voidpf pAddress)
{
	(void)pUser;
	free(pAddress);
}

void Compress(const void *pData, size_t uBytes, ByteBuffer *pOut)
{
	z_stream Stream;
	memset(&Stream, 0, sizeof(Stream));
	Stream.zalloc = AllocateForZlib;
	Stream.zfree = FreeForZlib;
	if(deflateInit(&Stream, Z_DEFAULT_COMPRESSION) != Z_OK)
	{
		Allocate(NULL, ~(size_t)0 >> 1);	//There is no other reason than the memory, and this says so.
	}
	Stream.next_in = (Bytef *)pData;
	Stream.avail_in = (uInt)uBytes;
	int iResult;
	do {
		const size_t uOld = pOut->Size();
		pOut->SetSize(uOld + PIECE);
		Stream.next_out = pOut->Data() + uOld;
		Stream.avail_out = PIECE;
		iResult = deflate(&Stream, Z_FINISH);
		pOut->SetSize(uOld + PIECE - Stream.avail_out);
	} while(iResult != Z_STREAM_END);
	deflateEnd(&Stream);
}

bool Decompress(const void *pData, size_t uBytes, ByteBuffer *pOut)
{
	z_stream Stream;
	memset(&Stream, 0, sizeof(Stream));
	Stream.zalloc = AllocateForZlib;
	Stream.zfree = FreeForZlib;
	if(inflateInit(&Stream) != Z_OK)
	{
		return Fail("There is not enough memory.");
	}
	pOut->Clear();
	Stream.next_in = (Bytef *)pData;
	Stream.avail_in = (uInt)uBytes;
	int iResult = Z_OK;
	while(iResult == Z_OK && pOut->Size() <= MAX_OBJECT_SIZE)
	{
		const size_t uOld = pOut->Size();
		const uint uRoom = (uOld < PIECE) ? PIECE : (uint)uOld;	//Twice as large each time.
		pOut->SetSize(uOld + uRoom);
		Stream.next_out = pOut->Data() + uOld;
		Stream.avail_out = uRoom;
		iResult = inflate(&Stream, Z_NO_FLUSH);
		pOut->SetSize(uOld + uRoom - Stream.avail_out);
	}
	inflateEnd(&Stream);
	return iResult == Z_STREAM_END;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
