////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME3D_RENDERER3D_H_
#define _GAME3D_RENDERER3D_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Renderer3D: draws meshes in memory, like that of a GameView:

            virtual void OnRender(Painter *pPainter)
            {
                this->Scene.Begin(this->Pixels(), this->ViewWidth(), this->ViewHeight());
                this->Scene.SetCamera(Vector3(0.0f, 1.5f, -5.0f), this->fYaw, this->fPitch);
                this->Scene.Draw(&this->Box, Matrix3D::RotateY(this->fAngle), &this->Wood);
                this->Scene.End();
            }

    Draw() finds out where the triangles are on the screen. End() draws them: the picture is split in bands of some
        lines, and all CPUs take bands until there are none left. So meshes and textures may not change before End().
    What is in front is found for every pixel, the order of Draw() does not matter.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Game/Texture.h"
#include "../Game/WorkerPool.h"
#include "Mesh.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Renderer3D {
public:
	Renderer3D(void);
	~Renderer3D(void);

	void Begin(uint *pPixels, int iWidth, int iHeight);	//0x00RRGGBB. Everything before the first Draw() is for this picture.
	//fYaw turns it to the right, fPitch up. 0, 0 looks along Z.
	void SetCamera(const Vector3 &vPosition, float fYaw, float fPitch);
	void LookAt(const Vector3 &vPosition, const Vector3 &vTarget);
	void SetFieldOfView(float fAngle) { this->fFieldOfView = fAngle; }	//From the left to the right edge.
	void SetBackground(uint uTop, uint uBottom) { this->uTopColor = uTop; this->uBottomColor = uBottom; }
	//vFrom is the direction that the light comes from. fAmbient, 0 to 1, is the light on surfaces that face away from it.
	void SetLight(const Vector3 &vFrom, float fAmbient) { this->vLight = vFrom.Normalized(); this->fAmbient = fAmbient; }

	void Draw(const Mesh *pMesh, const Matrix3D &mWorld, const Texture *pTexture);
	void Draw(const Mesh *pMesh, const Matrix3D &mWorld, uint uColor);
	void End(void);

	int TriangleCount(void) { return this->iTriangles; }	//In the picture: not those that face away or are outside of it.
	WorkerPool *Workers(void) { return &this->Pool; }

private:
	//A corner, from the camera: fZ is the distance.
	typedef struct _tag_Corner {
		float fX;
		float fY;
		float fZ;
		float fU;
		float fV;
		float fLight;
	} CORNER;

	//A value that changes evenly over the triangle.
	typedef struct _tag_Slope {
		float fStart;		//At the first corner.
		float fX;			//For each pixel to the right.
		float fY;			//For each line down.
	} SLOPE;

	typedef struct _tag_Triangle {
		float fX[3];
		float fY[3];
		int iTop;			//The first line.
		int iBottom;		//The line after the last one.
		SLOPE W;			//1 / distance. U and V are multiplied by it, because only then they change evenly.
		SLOPE U;
		SLOPE V;
		SLOPE Light;
		const Texture *pTexture;	//NULL for uColor.
		uint uColor;
	} TRIANGLE;

	Renderer3D(const Renderer3D &);
	Renderer3D &operator=(const Renderer3D &);

	void DrawMesh(const Mesh *pMesh, const Matrix3D &mWorld, const Texture *pTexture, uint uColor);
	void ClipTriangle(const CORNER *pA, const CORNER *pB, const CORNER *pC, const Texture *pTexture, uint uColor);
	void AddTriangle(const CORNER *pA, const CORNER *pB, const CORNER *pC, const Texture *pTexture, uint uColor);
	static void SetSlope(SLOPE *pSlope, const TRIANGLE *pTriangle, float fArea, float fA, float fB, float fC);
	static void DrawBand(void *pContext, int iBand);
	void FillTriangle(const TRIANGLE *pTriangle, int iFirst, int iLast);

	uint *pPixels;
	uint *pDepth;			//1 / distance of what is drawn for each pixel, as a whole number. 0 is nothing.
	int iDepthSize;
	int iWidth;
	int iHeight;

	Vector3 vCamera;
	float fYawSin, fYawCos;
	float fPitchSin, fPitchCos;
	float fFieldOfView;
	float fZoom;			//Pixels for a size of 1 at a distance of 1.
	Vector3 vLight;
	float fAmbient;
	uint uTopColor;
	uint uBottomColor;

	CORNER *pCorners;		//The vertices of the mesh that is being drawn.
	int iMaxCorners;
	TRIANGLE *pTriangles;
	int iTriangles;
	int iMaxTriangles;
	WorkerPool Pool;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
