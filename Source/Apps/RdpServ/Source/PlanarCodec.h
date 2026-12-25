////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_PLANARCODEC_H_
#define _RDPSERV_PLANARCODEC_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Makes a part of the picture smaller, without losing anything: "RDP 6.0 Bitmap Compression" of the document MS-RDPEGDI, for 32 bits per pixel.

    Red, green and blue are apart from each other, a row at a time. A row has the differences with the row before it. Most of them are 0 on a
        screen, and a value that repeats takes one byte.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PLANAR_MAX_WIDTH	64

namespace PlanarCodec {
	//The first pixel is the top left one, and uStride how many pixels a row of the picture has. The lowest row comes first in what it makes.
	//	uPadded is the width that it says, a multiple of 4: the last pixel of a row repeats for that. bAlpha is for clients that can not do without.
	//How many bytes it made, 0 if that is more than uSize.
	uint Compress(const uint *pPixels, uint uStride, uint uWidth, uint uHeight, uint uPadded, bool bAlpha, byte *pOut, uint uSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
