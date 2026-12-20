///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PICTURE_H_
#define _FORMS_PICTURE_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Picture: displays an Image (see "../Imaging/Image.h"), like a PNG file. Transparent parts display the BackColor, which is
        the color of the parent unless it is set.

            this->Logo.SetBounds(10, 10, 64, 64);
            this->Logo.SetSizeMode(PICTURE_ZOOM);
            if(!this->Logo.Load("C:\\Pictures\\Logo.png"))
            {
                MessageBox::Show(this, this->Logo.LoadErrorText(), "Logo", MB_OK, ICON_ERROR);
            }
            this->Add(&this->Logo);

    Load() reads a file into an Image that the picture owns. SetImage() displays one that the application owns instead, which
        many pictures can share; the application keeps it until the picture displays something else, and calls Invalidate()
        when it changes its pixels.
    SizeMode says where the picture goes: PICTURE_*. A disabled picture is drawn half transparent.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PICTURE_NORMAL		0	//At the top left, at its size: what does not fit is cut off.
#define PICTURE_CENTER		1	//In the middle, at its size.
#define PICTURE_STRETCH		2	//As large as the control, even if that changes its shape.
#define PICTURE_ZOOM		3	//As large as fits without changing its shape, in the middle.
#define PICTURE_AUTOSIZE	4	//The control is as large as the picture (and its border).

class Picture : public Control {
public:
	Picture(void);

	bool Load(const char *sPath);		//False: LoadError() says why, and it displays nothing.
	uint LoadError(void) { return this->uLoadError; }		//IMAGE_*, of the last Load().
	const char *LoadErrorText(void) { return Image::ErrorText(this->uLoadError); }
	void SetImage(Image *pImage);		//Owned by the application. NULL displays nothing.
	Image *GetImage(void) { return this->pImage; }		//What it displays, NULL for nothing.

	void SetSizeMode(uint uMode);		//PICTURE_*, PICTURE_NORMAL by default.
	uint SizeMode(void) { return this->uSizeMode; }
	void SetBorder(bool bBorder);		//A line around it, like a list has. None by default.
	bool Border(void) { return this->bBorder; }

	Rect ImageRect(void);				//Where the picture is drawn, in the control. Empty if it displays nothing.

protected:
	virtual void OnPaint(Painter *pPainter);

private:
	void Changed(void);					//The picture or how it is displayed changed: the size, then drawing.

	Image Loaded;						//What Load() read.
	Image *pImage;
	uint uLoadError;
	uint uSizeMode;
	bool bBorder;
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
