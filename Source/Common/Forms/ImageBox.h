////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_IMAGEBOX_H_
#define _FORMS_IMAGEBOX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ImageBox: displays an Image that can be larger than the control, with zoom and scroll bars. ImageView and Paint use it. Picture.h is
        the simple one, for a picture on a form.

            this->Box.SetPanning(true);
            this->Box.SetImage(&this->Photo);

    The application owns the image. It calls ImageChanged() when the image has another size, and InvalidateImage() when only pixels
        changed. Transparent parts display a pattern of gray squares.
    The wheel scrolls, and zooms with Ctrl. With SetPanning(true) it always zooms, and the left button drags the picture around.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "ScrollBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The zoom is in eighths, and doubles with each step, so that every pixel of the picture has the same size on the screen.
#define IMAGEBOX_MIN_ZOOM	1		//12%
#define IMAGEBOX_ACTUAL		8		//100%
#define IMAGEBOX_MAX_ZOOM	256		//3200%

class ImageBox : public Control {
public:
	ImageBox(void);

	void SetImage(Image *pImage);		//Owned by the application. NULL displays nothing.
	Image *GetImage(void) { return this->pImage; }
	void ImageChanged(void);			//It has another size, or is another picture.
	void InvalidateImage(const Rect &rPixels);	//This part of the image has other pixels.

	void SetFit(void);					//All of it is seen, smaller when it has to be, also when the control changes size.
	bool IsFit(void) { return this->bFit; }
	void SetZoom(int iZoom);			//In eighths. The middle stays in the middle.
	void ZoomIn(void);
	void ZoomOut(void);
	int Percent(void);					//The zoom as it is displayed, also when it fits.

	void SetPanning(bool bPanning) { this->bPanning = bPanning; }

	Rect ImageRect(void);				//Where the image is in the control, the parts that can not be seen included.
	//The pixel of the image at a place in the control. False if it is beside the image: the pixel is then outside of it.
	bool PixelAt(int iX, int iY, int *pX, int *pY);

	EventHandler ZoomChanged;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnResize(void);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void Layout(void);								//The scroll bars, from the sizes.
	void ZoomAt(int iZoom, int iX, int iY);			//The pixel at this place stays there.
	void ZoomStep(bool bIn, int iX, int iY);
	int Scaled(int iPixels, int iZoom);				//At least 1.
	void ScrollBy(int iX, int iY);
	void OnScroll(Component *pSender);
	Rect View(void);								//The control without the scroll bars.

	Image *pImage;
	int iZoom;
	bool bFit;
	bool bPanning;
	int iPanX;				//The last place of the mouse while it drags the picture.
	int iPanY;
	ScrollBar Horizontal;
	ScrollBar Vertical;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
