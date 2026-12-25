////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_SURFACE_H_
#define _RDPSERV_SURFACE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The picture that a client sees, in memory: 0x00RRGGBB, a row at a time from the top. It is divided in tiles, and knows which of them
        have changed since they were sent.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/Fonts/Font.h"
#include "../../../Common/UI/Canvas.h"
#include "../../../Common/UI/Theme.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The same as those of RemoteScreen. The width has to be a multiple of 4. One with 4 bytes for each pixel fits in a packet of 16 KB.
#define TILE_WIDTH		SCREEN_TILE_WIDTH
#define TILE_HEIGHT		SCREEN_TILE_HEIGHT

class Surface {
public:
	Surface(void);
	~Surface(void);

	bool Create(uint uWidth, uint uHeight);		//False without memory.

	int Width(void) const { return this->iWidth; }
	int Height(void) const { return this->iHeight; }
	uint *Pixels(void) { return this->pPixels; }		//Call Changed() after writing there.
	const uint *Row(int iY) const { return this->pPixels + iY * this->iWidth; }

	//Colors can be a COLOR_* of Theme.h. What is outside of the picture is left out.
	void FillRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor);
	void DrawRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor);
	void DrawText(const Font *pFont, int iX, int iY, const char *sText, uint uColor);

	void Changed(int iX, int iY, int iRectWidth, int iRectHeight);
	void TilesChanged(const uint *pTiles);	//SYSSCREENSTATE::uTiles
	void AllChanged(void) { this->Changed(0, 0, this->iWidth, this->iHeight); }
	//The next tile that has changed, as its place in pixels. It counts as sent then. False if there is none.
	bool NextTile(int *pX, int *pY);

private:
	//Not copied: two objects would free the same pixels.
	Surface(const Surface &);
	Surface &operator=(const Surface &);

	bool Clip(int *pX, int *pY, int *pWidth, int *pHeight) const;

	uint *pPixels;
	int iWidth;
	int iHeight;
	byte *pChanged;		//For each tile.
	uint uTiles;
	uint uAcross;
	uint uNext;			//Where NextTile() goes on, so that all of them get their turn.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
