////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_IMAGE_H_
#define _IMAGING_IMAGE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Image: a picture in memory, Width() x Height() pixels of 0xAARRGGBB, a row at a time from the top. Alpha 255 is
        opaque and 0 is transparent; the colors are not multiplied by the alpha. Painter::DrawImage() and the Picture
        control of the Forms library draw it, blending what is not opaque with what is under it.

            Image Logo;
            if(!Logo.Load("C:\\Pictures\\Logo.png"))
            {
                printf("%s\n", Logo.ErrorText());
            }
            ...
            pPainter->DrawImage(10, 10, &Logo);

    Load() and LoadMemory() read PNG and BMP, see PNG.h and BMP.h. "../ImageWriter" saves them.
        Create() makes one to draw on, with SetPixel() or Pixels().
    An application that uses it names the directory in its Build.bat: BuildApplication.bat "%~dp0" NAME Imaging (the Forms
        library needs it too: Forms Imaging).
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ARGB(uAlpha, uRed, uGreen, uBlue) \
	((((uint)(uAlpha)) << 24) | (((uint)(uRed)) << 16) | (((uint)(uGreen)) << 8) | ((uint)(uBlue)))
#define ARGB_ALPHA(uColor)		((uColor) >> 24)
#define ARGB_OPAQUE(uRgb)		(0xFF000000u | (uRgb))		//An RGB() color. For a COLOR_*: ARGB_OPAQUE(Theme::Color(COLOR_SELECT)).

#define IMAGE_OK				0
#define IMAGE_ERROR_FILE		1	//The file could not be opened or read.
#define IMAGE_ERROR_FORMAT		2	//Not a kind of picture that it reads.
#define IMAGE_ERROR_DAMAGED		3	//It is, but something in it is wrong or missing.
#define IMAGE_ERROR_UNSUPPORTED	4	//It uses something that the reader does not do.
#define IMAGE_ERROR_SIZE		5	//0 pixels, or more than IMAGE_MAX_SIZE on a side or IMAGE_MAX_PIXELS in all.
#define IMAGE_ERROR_MEMORY		6

#define IMAGE_MAX_SIZE			16384
#define IMAGE_MAX_PIXELS		(16 * 1024 * 1024)	//64 MB of pixels.
#define IMAGE_MAX_FILE			(64 * 1024 * 1024)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Image {
public:
	Image(void);
	~Image(void);

	bool Load(const char *sPath);						//False: Error() says why, and it is empty.
	bool LoadMemory(const void *pData, uint uSize);		//The bytes of a file, like a PNG built into an application.
	bool Create(int iWidth, int iHeight, uint uColor = 0);	//Every pixel uColor, 0 is transparent.
	void Clear(void);									//Empty: no pixels.

	bool IsEmpty(void) const { return this->pPixels == NULL; }
	int Width(void) const { return this->iWidth; }
	int Height(void) const { return this->iHeight; }

	//Width() * Height() pixels, NULL when it is empty. Painter draws them as they are when it is drawn again.
	uint *Pixels(void) { return this->pPixels; }
	const uint *Pixels(void) const { return this->pPixels; }
	uint GetPixel(int iX, int iY) const;				//0 outside of it.
	void SetPixel(int iX, int iY, uint uColor);			//Nothing outside of it.

	uint Error(void) const { return this->uError; }		//IMAGE_*, of the last Load...() or Create().
	const char *ErrorText(void) const { return ErrorText(this->uError); }
	static const char *ErrorText(uint uError);

private:
	friend uint DecodePNG(const byte *pData, uint uSize, Image *pImage);

	//Not copied: two objects would free the same pixels.
	Image(const Image &);
	Image &operator=(const Image &);

	bool Allocate(int iWidth, int iHeight);				//The pixels, not set. Sets uError.

	uint *pPixels;
	int iWidth;
	int iHeight;
	uint uError;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
