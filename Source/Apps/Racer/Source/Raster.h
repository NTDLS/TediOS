////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RASTER_H_
#define _RACER_RASTER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Raster: draws triangles with textures, for the racing game. Other than the Renderer3D of the Game3D library it smooths the
        textures (four pixels of the texture for each one on the screen, from a copy that has the right size for the distance),
        has light in color for every corner, fog, and can blend. It needs a CPU with SSE2, which does four numbers at a time.

            Scene.Begin(pPixels, 960, 600);
            Scene.SetCamera(vPlace, fYaw, fPitch, fRoll, 1.2f);
            Scene.SetPoint(&Points[0], vWorld, fU, fV, vLight);
            ...
            Scene.Triangle(&Points[0], &Points[1], &Points[2], &Road, RASTER_SOLID);
            Scene.End();

    Triangle() only collects them. End() draws all of them: the picture is split in bands, and all CPUs take bands until none are
        left. The solid ones come first, then the others in the order of the calls: those should go from far to near.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/WorkerPool.h"
#include "../../../Common/Game3D/Math3D.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//How a triangle is drawn.
#define RASTER_SOLID	0
#define RASTER_CUT		1	//With holes, like a tree: smooth at the edges, what is behind the holes stays.
#define RASTER_BLEND	2	//Over what is there, like smoke and shadows.
#define RASTER_ADD		3	//Added to what is there: lights and reflections.

//The corner of a triangle, after SetPoint().
typedef struct _tag_Raster_Point {
	float fX;				//From the camera: to the right, up, and ahead.
	float fY;
	float fZ;
	float fU;				//In the texture, 1 is its whole width.
	float fV;
	float fLight[4];		//Blue, green, red: 1 is the color of the texture. The last one is for its alpha.
	float fScreenX;
	float fScreenY;
	float fW;				//1 / fZ
	uint uOutside;			//One bit for each side of the picture that it is out of.
} RASTERPOINT;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A texture with smaller and smaller copies of itself, for what is further away.

#define MIP_LEVELS		12

class MipTexture {
public:
	MipTexture(void);
	~MipTexture(void);

	//0xAARRGGBB. The sizes are powers of two, 2048 at most. The right and lower edge go on at the other side if it repeats.
	bool Create(const uint *pPixels, int iWidth, int iHeight, bool bRepeat = true);

	const uint *pLevels[MIP_LEVELS];	//One more column and line than the size, for the pixels next to the last ones.
	int iWidth;
	int iHeight;
	int iLevels;

private:
	MipTexture(const MipTexture &);
	MipTexture &operator=(const MipTexture &);

	uint *pMemory;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Raster {
public:
	Raster(void);
	~Raster(void);

	void Begin(uint *pPixels, int iWidth, int iHeight);		//0x00RRGGBB
	//fYaw turns it to the right, fPitch up, fRoll to the right. fFieldOfView is from the left to the right edge.
	void SetCamera(const Vector3 &vPlace, float fYaw, float fPitch, float fRoll, float fFieldOfView);
	void SetFog(uint uColor, float fHalf);					//Half of the color of what is fHalf meters away is fog.
	const Vector3 &Camera(void) const { return this->vCamera; }
	const Vector3 &Right(void) const { return this->vRight; }
	const Vector3 &Up(void) const { return this->vUp; }
	const Vector3 &Forward(void) const { return this->vForward; }

	void SetPoint(RASTERPOINT *pOut, const Vector3 &vWorld, float fU, float fV, float fRed, float fGreen, float fBlue, float fAlpha = 1.0f) const;
	//fBias over 1 draws it in front of what is at the same place, like a shadow on the road.
	void Triangle(const RASTERPOINT *pA, const RASTERPOINT *pB, const RASTERPOINT *pC, const MipTexture *pTexture, int iMode,
		float fBias = 1.0f, bool bFog = true);
	void Quad(const RASTERPOINT *pA, const RASTERPOINT *pB, const RASTERPOINT *pC, const RASTERPOINT *pD, const MipTexture *pTexture, int iMode,
		float fBias = 1.0f, bool bFog = true);
	//Turned to the camera. vPlace is its middle.
	void Sprite(const Vector3 &vPlace, float fWidth, float fHeight, const MipTexture *pTexture, int iMode, float fRed, float fGreen,
		float fBlue, float fAlpha = 1.0f, bool bFog = true);
	bool IsVisible(const Vector3 &vCenter, float fRadius) const;	//Maybe, when it is true.
	void End(WorkerPool *pPool);

	//After End(): 1 / distance of what is drawn there, about 0 for the sky.
	float DepthAt(int iX, int iY) const { return this->pDepth[iY * this->iWidth + iX]; }
	bool Project(const Vector3 &vWorld, int *pX, int *pY) const;	//False if it is not in the picture.
	int Triangles(void) const { return this->iSolid + this->iOther; }

private:
	typedef struct _tag_Raster_Triangle {
		float fPlace[4];		//1 / z, and u and v multiplied by it, because only these change evenly on the screen.
		float fPlaceX[4];		//For each pixel to the right.
		float fPlaceY[4];		//For each line down.
		float fLight[4];		//The same for the light.
		float fLightX[4];
		float fLightY[4];
		float fX;				//Where fPlace and fLight are.
		float fY;
		float fCornerX[3];		//From the top down.
		float fCornerY[3];
		float fSlopeLong;		//X for each line, from the first corner to the last one, and of the two other sides.
		float fSlopeTop;
		float fSlopeBottom;
		float fBias;
		const MipTexture *pTexture;
		int iTop;
		int iBottom;
		int iMode;
		bool bFog;
	} TRIANGLE;

	Raster(const Raster &);
	Raster &operator=(const Raster &);

	void AddTriangle(const RASTERPOINT *pA, const RASTERPOINT *pB, const RASTERPOINT *pC, const MipTexture *pTexture, int iMode, float fBias, bool bFog);
	void Place(RASTERPOINT *pPoint) const;
	static void DrawBand(void *pContext, int iBand);
	static void DrawBandTimed(void *pContext, int iBand);	//TEMP
	template <int MODE> void Fill(const TRIANGLE *pTriangle, int iFirst, int iLast);

	uint *pPixels;
	float *pDepth;
	int iDepthSize;
	int iWidth;
	int iHeight;

	Vector3 vCamera;
	Vector3 vRight;
	Vector3 vUp;
	Vector3 vForward;
	float fZoom;
	float fSideX;				//What is seen to the side and up for every meter ahead.
	float fSideY;

	uint uFogColor;
	float fFogScale;
	short iFog[256];			//0 to 128, for the distance.

	TRIANGLE *pTriangles;		//The solid ones from the start, the others from the end.
	int iSolid;
	int iOther;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
