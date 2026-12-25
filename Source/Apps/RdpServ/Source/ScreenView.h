////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_SCREENVIEW_H_
#define _RDPSERV_SCREENVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The screen of the system in the picture of the client. When that is larger, it is in the middle with black around it: the text of the shell, or
        a game with a size of its own.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "Surface.h"
#include "TextView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ScreenView {
public:
	ScreenView(void);
	~ScreenView(void);

	//The pixels of the screen in graphics mode, for RemoteScreen::Read().
	bool Create(uint uWidth, uint uHeight);		//False without memory.
	uint *Pixels(void) { return this->pPixels; }
	uint Width(void) const { return this->uWidth; }
	uint Height(void) const { return this->uHeight; }

	void DrawAll(void) { this->bAll = true; }	//The next time: the picture is a new one.
	//What has changed. The picture has to be large enough.
	void Draw(Surface *pSurface, const SYSSCREENSTATE *pState, const ushort *pText);

	//Where the screen is in the picture.
	int Left(void) const { return this->iLeft; }
	int Top(void) const { return this->iTop; }

private:
	//Not copied: two objects would free the same pixels.
	ScreenView(const ScreenView &);
	ScreenView &operator=(const ScreenView &);

	void DrawTile(Surface *pSurface, uint uX, uint uY) const;

	uint *pPixels;
	uint uWidth;
	uint uHeight;
	int iLeft;
	int iTop;
	uint uDrawnWidth;		//Of the screen, the last time.
	uint uDrawnHeight;
	bool bDrawnText;
	bool bAll;
	TextView Text;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
