////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MAZE_MAZERENDERER_H_
#define _MAZE_MAZERENDERER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MazeRenderer: draws the world as the player sees it, with a method from before there were graphics cards: the walls are all
        as high as the room, so one ray for each column of the picture is enough. Floor and ceiling are drawn line by line,
        because every line of them is at one distance. Monsters and things are flat pictures that always face the player.
    The picture is split into bands from left to right, and two CPUs draw them at the same time.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/Game.h"
#include "MazeWorld.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAZE_VIEW_WIDTH		640
#define MAZE_VIEW_HEIGHT	400
#define MAZE_BANDS			16

#define MAZE_TEXTURES		8		//The walls by CELL_* - 1, the floor and the ceiling.

//The pictures in Sprites.png.
#define SPRITE_SLIME		0		//Two for walking, one hit or biting, one dead. The bat has the same.
#define SPRITE_BAT			4
#define SPRITE_COIN			8		//Four, it turns around.
#define SPRITE_KEY			12
#define SPRITE_MEDKIT		13
#define SPRITE_AMMO			14
#define SPRITE_LAMP			15
#define SPRITE_PISTOL		16		//And when it fires.
#define SPRITE_COUNT		18

class MazeRenderer {
public:
	bool Load(void);					//The pictures of AppData\Maze. False: ErrorText() says why.
	const char *ErrorText(void) const { return this->sError; }

	//Draws into pPixels, MAZE_VIEW_WIDTH * MAZE_VIEW_HEIGHT. iLookUp is in lines, fTime in seconds. bFlash: a shot lights the room.
	void Draw(uint *pPixels, MazeWorld *pWorld, int iLookUp, float fTime, bool bFlash);
	const SpriteSheet *Sprites(void) const { return &this->SpritePictures; }
	WorkerPool *Workers(void) { return &this->Pool; }

private:
	//A monster or a thing, where it is in the picture.
	typedef struct _tag_Maze_Sprite {
		float fDepth;
		int iLeft;						//Can be outside of the picture.
		int iTop;
		int iSize;						//In pixels, it is square.
		const Texture *pTexture;
	} SPRITE;

	static void DrawBandProc(void *pContext, int iBand);
	void DrawBand(int iBand);
	void DrawFloors(int iLeft, int iRight);
	void DrawWall(int iX);
	void DrawSprite(const SPRITE *pSprite, int iLeft, int iRight);
	void FindSprites(float fTime);
	uint LightAt(float fDepth) const;

	Texture Textures[MAZE_TEXTURES];
	Texture SpriteTextures[SPRITE_COUNT];
	SpriteSheet SpritePictures;			//For those that are drawn over the picture.
	const char *sError;
	WorkerPool Pool;

	//This frame.
	uint *pPixels;
	MazeWorld *pWorld;
	Vector2 vPlayer;
	Vector2 vForward;
	Vector2 vRight;
	int iHorizon;						//The line at the height of the eyes.
	uint uBrightness;					//Added when a shot lights the room.
	float fDepths[MAZE_VIEW_WIDTH];		//Of the wall in each column, for what is behind it.
	SPRITE Found[MAZE_MAX_THINGS];		//From far to near.
	int iFound;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
