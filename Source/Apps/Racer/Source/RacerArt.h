////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERART_H_
#define _RACER_RACERART_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RacerArt: every picture of the racing game. They are calculated when a track starts, from noise and simple shapes, so there are
        no files with pictures. Also THEME, what a track looks like: its light, sky and landscape.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game3D/Math3D.h"
#include "Raster.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define THEME_LAKE		0
#define THEME_CANYON	1
#define THEME_CITY		2
#define THEME_COUNT		3

//Red, green, blue. 1 is the color of a texture as it is.
typedef struct _tag_Light_Color {
	float fRed;
	float fGreen;
	float fBlue;
} LIGHTCOLOR;

typedef struct _tag_Theme {
	const char *sName;
	const char *sText;
	bool bNight;				//With lamps, headlights and stars.
	float fSunYaw;				//Where the sun is, or the moon.
	float fSunPitch;
	LIGHTCOLOR Sun;
	LIGHTCOLOR Ambient;			//The light in the shadow.
	uint uSkyTop;
	uint uSkyHorizon;
	uint uFog;
	float fFogHalf;				//See Raster::SetFog().
	uint uMap;					//The color of the track on the map.
} THEME;

#define TEXTURE_WHITE		0
#define TEXTURE_ROAD		1
#define TEXTURE_GROUND		2
#define TEXTURE_ROCK		3
#define TEXTURE_KERB		4
#define TEXTURE_RAIL		5
#define TEXTURE_CONCRETE	6
#define TEXTURE_TUNNEL		7
#define TEXTURE_CROWD		8
#define TEXTURE_CHECKERS	9
#define TEXTURE_ADS			10
#define TEXTURE_ARROWS		11
#define TEXTURE_TOWER		12
#define TEXTURE_OFFICE		13
#define TEXTURE_TREE		14		//TREE_KINDS of them.
#define TREE_KINDS			4
#define TEXTURE_SKY			18
#define TEXTURE_MIRROR		19		//What the paint of the cars reflects.
#define TEXTURE_GLOW		20
#define TEXTURE_SMOKE		21
#define TEXTURE_SHADOW		22
#define TEXTURE_WATER		23
#define TEXTURE_SKID		24
#define TEXTURE_BALLOON		25
#define TEXTURE_COUNT		26

#define SKY_LOW				(-0.10f)	//The angle above the horizon of the lower edge of the sky.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RacerArt {
public:
	static const THEME *Theme(int iTheme);

	bool Create(int iTheme);			//False if there is not enough memory.
	const MipTexture *Get(int iTexture) const { return &this->Textures[iTexture]; }

	//Smooth random heights, -1 to 1. With iPeriod, the same ones come again after that many.
	static float Noise(float fX, float fY, int iPeriod = 0, uint uSeed = 0);
	static float Clouds(float fX, float fY, int iOctaves, int iPeriod = 0, uint uSeed = 0);	//Noise with finer noise on it.
	static uint SkyColor(const THEME *pTheme, float fYaw, float fPitch);	//Without the clouds.

private:
	uint *Canvas(int iWidth, int iHeight);	//To draw the next one on, filled with 0.
	bool Finish(int iTexture, bool bRepeat = true);

	void MakeGround(const THEME *pTheme, int iTheme);
	void MakeRoad(int iTheme);
	void MakeWalls(void);
	void MakeSigns(void);
	void MakeHouses(void);
	void MakeTrees(int iTheme);
	void MakePine(uint uLeaf, bool bSnow);
	void MakeLeafTree(uint uLeaf, float fCrown);
	void MakeCactus(void);
	void MakeRockPile(void);
	void MakePalm(void);
	void MakeSky(const THEME *pTheme, int iTheme);
	void MakeEffects(const THEME *pTheme);

	MipTexture Textures[TEXTURE_COUNT];
	uint *pCanvas;
	int iCanvasWidth;
	int iCanvasHeight;
	bool bFailed;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
