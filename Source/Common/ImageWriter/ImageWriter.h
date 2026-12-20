////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGEWRITER_IMAGEWRITER_H_
#define _IMAGEWRITER_IMAGEWRITER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ImageWriter: saves an Image as a PNG or BMP file, the extension says which.

            const char *sError;
            if(!ImageWriter::Save(&Picture, "C:\\Drawing.png", &sError))
            {
                MessageBox::Show(this, sError, "Save", MB_OK, ICON_ERROR);
            }

    PNG keeps everything, also the alpha. BMP has no alpha: what is transparent gets mixed with white.
    A file that is there already is only replaced when the new one is complete.

    It is not part of Imaging because it needs zlib, which only a few applications use. An application names all of them in its Build.bat:
        BuildApplication.bat "%~dp0" NAME Imaging ImageWriter Zip Zlib
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Imaging/Image.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace ImageWriter {
	bool CanSave(const char *sPath);	//It has the extension of a kind that Save() makes.
	//The path must be complete. False with the reason in *sError.
	bool Save(const Image *pImage, const char *sPath, const char **sError);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
