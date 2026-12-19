////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME3D_RENDERER3D_CPP_
#define _GAME3D_RENDERER3D_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Renderer3D.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2") //Games call these many times for every frame.

#include "../STDLib.H"
#include "Renderer3D.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NEAR_DISTANCE	0.1f			//What is closer is cut off: it can not be divided by a distance of 0.
#define DEPTH_SCALE		67108864.0f		//2^26: 1 / NEAR_DISTANCE times this fits in an int.
#define BAND_LINES		16
#define SPAN_PIXELS		16				//The exact place in the texture is found this often, and is even in between.
#define TEXTURE_SCALE	65536.0f

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Renderer3D::Renderer3D(void)
{
	this->pPixels = NULL;
	this->pDepth = NULL;
	this->iDepthSize = 0;
	this->iWidth = 0;
	this->iHeight = 0;
	this->fFieldOfView = PI / 2.5f;
	this->fZoom = 1.0f;
	this->uTopColor = 0;
	this->uBottomColor = 0;
	this->pCorners = NULL;
	this->iMaxCorners = 0;
	this->pTriangles = NULL;
	this->iTriangles = 0;
	this->iMaxTriangles = 0;
	this->SetLight(Vector3(-0.5f, 1.0f, -0.6f), 0.3f);
	this->SetCamera(Vector3(), 0.0f, 0.0f);
}

Renderer3D::~Renderer3D(void)
{
	delete [] this->pDepth;
	delete [] this->pCorners;
	delete [] this->pTriangles;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Starts a new picture. Nothing is drawn before End().
void Renderer3D::Begin(uint *pPixels, int iWidth, int iHeight)
{
	this->pPixels = pPixels;
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	this->iTriangles = 0;
	if(iWidth * iHeight > this->iDepthSize)
	{
		delete [] this->pDepth;
		this->iDepthSize = iWidth * iHeight;
		this->pDepth = new uint[this->iDepthSize];
	}
	this->fZoom = (float)iWidth / 2.0f / GameMath::Tan(this->fFieldOfView / 2.0f);
}

void Renderer3D::SetCamera(const Vector3 &vPosition, float fYaw, float fPitch)
{
	this->vCamera = vPosition;
	this->fYawSin = GameMath::Sin(fYaw);
	this->fYawCos = GameMath::Cos(fYaw);
	this->fPitchSin = GameMath::Sin(fPitch);
	this->fPitchCos = GameMath::Cos(fPitch);
}

//Finds the angles that point the camera at vTarget.
void Renderer3D::LookAt(const Vector3 &vPosition, const Vector3 &vTarget)
{
	const Vector3 vTo = vTarget - vPosition;
	const float fFlat = GameMath::Sqrt(vTo.fX * vTo.fX + vTo.fZ * vTo.fZ);
	this->SetCamera(vPosition, GameMath::Atan2(vTo.fX, vTo.fZ), GameMath::Atan2(vTo.fY, fFlat));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Renderer3D::Draw(const Mesh *pMesh, const Matrix3D &mWorld, const Texture *pTexture)
{
	this->DrawMesh(pMesh, mWorld, (pTexture && !pTexture->IsEmpty()) ? pTexture : NULL, 0x00FFFFFF);
}

void Renderer3D::Draw(const Mesh *pMesh, const Matrix3D &mWorld, uint uColor)
{
	this->DrawMesh(pMesh, mWorld, NULL, uColor);
}

//Where each vertex is, seen from the camera, and how much light it gets. Then passes on the triangles.
void Renderer3D::DrawMesh(const Mesh *pMesh, const Matrix3D &mWorld, const Texture *pTexture, uint uColor)
{
	const int iVertices = pMesh->VertexCount();
	if(iVertices > this->iMaxCorners)
	{
		delete [] this->pCorners;
		this->iMaxCorners = iVertices;
		this->pCorners = new CORNER[iVertices];
	}

	const VERTEX3D *pVertex = pMesh->Vertices();
	for(int iVertex = 0; iVertex < iVertices; iVertex++, pVertex++)
	{
		const Vector3 vAt = mWorld.Point(pVertex->vPosition) - this->vCamera;
		const float fForward = vAt.fX * this->fYawSin + vAt.fZ * this->fYawCos;
		CORNER *pCorner = &this->pCorners[iVertex];
		pCorner->fX = vAt.fX * this->fYawCos - vAt.fZ * this->fYawSin;
		pCorner->fY = vAt.fY * this->fPitchCos - fForward * this->fPitchSin;
		pCorner->fZ = vAt.fY * this->fPitchSin + fForward * this->fPitchCos;
		pCorner->fU = pVertex->fU;
		pCorner->fV = pVertex->fV;
		const float fFacing = mWorld.Direction(pVertex->vNormal).Normalized().Dot(this->vLight);
		pCorner->fLight = this->fAmbient + ((fFacing > 0.0f) ? fFacing * (1.0f - this->fAmbient) : 0.0f);
	}

	const int *pIndex = pMesh->Triangles();
	for(int iTriangle = 0; iTriangle < pMesh->TriangleCount(); iTriangle++, pIndex += 3)
	{
		this->ClipTriangle(&this->pCorners[pIndex[0]], &this->pCorners[pIndex[1]], &this->pCorners[pIndex[2]], pTexture, uColor);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Cuts off what is behind the camera or too close to it. What is left has three or four corners.
void Renderer3D::ClipTriangle(const CORNER *pA, const CORNER *pB, const CORNER *pC, const Texture *pTexture, uint uColor)
{
	const CORNER *pFrom[3] = { pA, pB, pC };
	if(pA->fZ >= NEAR_DISTANCE && pB->fZ >= NEAR_DISTANCE && pC->fZ >= NEAR_DISTANCE)
	{
		this->AddTriangle(pA, pB, pC, pTexture, uColor);
		return;
	}

	CORNER Kept[4];
	int iKept = 0;
	for(int iCorner = 0; iCorner < 3; iCorner++)
	{
		const CORNER *pThis = pFrom[iCorner];
		const CORNER *pNext = pFrom[(iCorner + 1) % 3];
		const bool bThis = pThis->fZ >= NEAR_DISTANCE;
		const bool bNext = pNext->fZ >= NEAR_DISTANCE;
		if(bThis)
		{
			Kept[iKept++] = *pThis;
		}
		if(bThis != bNext)
		{
			const float fPart = (NEAR_DISTANCE - pThis->fZ) / (pNext->fZ - pThis->fZ);
			CORNER *pCut = &Kept[iKept++];
			pCut->fX = GameMath::Lerp(pThis->fX, pNext->fX, fPart);
			pCut->fY = GameMath::Lerp(pThis->fY, pNext->fY, fPart);
			pCut->fZ = NEAR_DISTANCE;
			pCut->fU = GameMath::Lerp(pThis->fU, pNext->fU, fPart);
			pCut->fV = GameMath::Lerp(pThis->fV, pNext->fV, fPart);
			pCut->fLight = GameMath::Lerp(pThis->fLight, pNext->fLight, fPart);
		}
	}
	for(int iCorner = 2; iCorner < iKept; iCorner++)
	{
		this->AddTriangle(&Kept[0], &Kept[iCorner - 1], &Kept[iCorner], pTexture, uColor);
	}
}

//How much a value changes per pixel, from what it is at the three corners.
void Renderer3D::SetSlope(SLOPE *pSlope, const TRIANGLE *pTriangle, float fArea, float fA, float fB, float fC)
{
	const float fX1 = pTriangle->fX[1] - pTriangle->fX[0];
	const float fY1 = pTriangle->fY[1] - pTriangle->fY[0];
	const float fX2 = pTriangle->fX[2] - pTriangle->fX[0];
	const float fY2 = pTriangle->fY[2] - pTriangle->fY[0];
	pSlope->fStart = fA;
	pSlope->fX = ((fB - fA) * fY2 - (fC - fA) * fY1) / fArea;
	pSlope->fY = ((fC - fA) * fX1 - (fB - fA) * fX2) / fArea;
}

//Up to the next whole number. Only for what is on the screen, see the limits in the functions below.
static int Ceiling(float fValue)
{
	const int iValue = (int)fValue;
	return ((float)iValue < fValue) ? iValue + 1 : iValue;
}

//Puts a triangle on the screen: divides by the distance, leaves out what can not be seen, and prepares the values that
//	FillTriangle() steps through. No corner may be closer than NEAR_DISTANCE.
void Renderer3D::AddTriangle(const CORNER *pA, const CORNER *pB, const CORNER *pC, const Texture *pTexture, uint uColor)
{
	const CORNER *pFrom[3] = { pA, pB, pC };
	TRIANGLE New;
	float fW[3];
	for(int iCorner = 0; iCorner < 3; iCorner++)
	{
		fW[iCorner] = 1.0f / pFrom[iCorner]->fZ;
		New.fX[iCorner] = (float)this->iWidth / 2.0f + pFrom[iCorner]->fX * this->fZoom * fW[iCorner];
		New.fY[iCorner] = (float)this->iHeight / 2.0f - pFrom[iCorner]->fY * this->fZoom * fW[iCorner];
	}

	//Positive when the corners are clockwise: the outside faces the camera.
	const float fArea = (New.fX[1] - New.fX[0]) * (New.fY[2] - New.fY[0]) - (New.fX[2] - New.fX[0]) * (New.fY[1] - New.fY[0]);
	if(fArea < 0.01f)
	{
		return;
	}

	const float fLeft = GameMath::Min(New.fX[0], GameMath::Min(New.fX[1], New.fX[2]));
	const float fRight = GameMath::Max(New.fX[0], GameMath::Max(New.fX[1], New.fX[2]));
	const float fTop = GameMath::Min(New.fY[0], GameMath::Min(New.fY[1], New.fY[2]));
	const float fBottom = GameMath::Max(New.fY[0], GameMath::Max(New.fY[1], New.fY[2]));
	if(fRight <= 0.0f || fLeft >= (float)this->iWidth || fBottom <= 0.0f || fTop >= (float)this->iHeight)
	{
		return;
	}
	New.iTop = (fTop > 0.5f) ? Ceiling(fTop - 0.5f) : 0;
	New.iBottom = (fBottom < (float)this->iHeight) ? Ceiling(fBottom - 0.5f) : this->iHeight;
	if(New.iTop >= New.iBottom)
	{
		return; //It is between two lines.
	}

	const float fWide = pTexture ? (float)pTexture->Width() * TEXTURE_SCALE : 0.0f;
	const float fHigh = pTexture ? (float)pTexture->Height() * TEXTURE_SCALE : 0.0f;
	SetSlope(&New.W, &New, fArea, fW[0], fW[1], fW[2]);
	SetSlope(&New.U, &New, fArea, pA->fU * fWide * fW[0], pB->fU * fWide * fW[1], pC->fU * fWide * fW[2]);
	SetSlope(&New.V, &New, fArea, pA->fV * fHigh * fW[0], pB->fV * fHigh * fW[1], pC->fV * fHigh * fW[2]);
	SetSlope(&New.Light, &New, fArea, pA->fLight * TEXTURE_SCALE, pB->fLight * TEXTURE_SCALE, pC->fLight * TEXTURE_SCALE);
	New.pTexture = pTexture;
	New.uColor = uColor;

	if(this->iTriangles == this->iMaxTriangles)
	{
		this->iMaxTriangles = this->iMaxTriangles ? this->iMaxTriangles * 2 : 1024;
		TRIANGLE *pNew = new TRIANGLE[this->iMaxTriangles];
		if(this->pTriangles)
		{
			memcpy(pNew, this->pTriangles, this->iTriangles * sizeof(TRIANGLE));
		}
		delete [] this->pTriangles;
		this->pTriangles = pNew;
	}
	this->pTriangles[this->iTriangles++] = New;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Renderer3D::End(void)
{
	if(this->pPixels)
	{
		this->Pool.Run(DrawBand, this, (this->iHeight + BAND_LINES - 1) / BAND_LINES);
	}
}

//Runs on all CPUs at once: only its own lines may change.
void Renderer3D::DrawBand(void *pContext, int iBand)
{
	Renderer3D *pScene = (Renderer3D *)pContext;
	const int iFirst = iBand * BAND_LINES;
	const int iLast = GameMath::Min(iFirst + BAND_LINES, pScene->iHeight);
	for(int iLine = iFirst; iLine < iLast; iLine++)
	{
		const uint uColor = GameMath::MixColors(pScene->uTopColor, pScene->uBottomColor, (uint)(iLine * 256 / pScene->iHeight));
		uint *pPixel = pScene->pPixels + iLine * pScene->iWidth;
		for(int iColumn = 0; iColumn < pScene->iWidth; iColumn++)
		{
			*pPixel++ = uColor;
		}
	}
	memset(pScene->pDepth + iFirst * pScene->iWidth, 0, (iLast - iFirst) * pScene->iWidth * sizeof(uint));

	for(int iTriangle = 0; iTriangle < pScene->iTriangles; iTriangle++)
	{
		const TRIANGLE *pTriangle = &pScene->pTriangles[iTriangle];
		if(pTriangle->iTop < iLast && pTriangle->iBottom > iFirst)
		{
			pScene->FillTriangle(pTriangle, iFirst, iLast);
		}
	}
}

//Draws the lines of a triangle from iFirst up to iLast. Runs for several bands at once, so it changes nothing else.
void Renderer3D::FillTriangle(const TRIANGLE *pTriangle, int iFirst, int iLast)
{
	const int iTop = (pTriangle->iTop > iFirst) ? pTriangle->iTop : iFirst;
	const int iBottom = (pTriangle->iBottom < iLast) ? pTriangle->iBottom : iLast;
	const Texture *pTexture = pTriangle->pTexture;
	const uint *pTexels = pTexture ? pTexture->Pixels() : NULL;
	const uint uMaskX = pTexture ? (uint)(pTexture->Width() - 1) : 0;
	const uint uMaskY = pTexture ? (uint)(pTexture->Height() - 1) : 0;
	const uint uWidthBits = pTexture ? pTexture->WidthBits() : 0;

	const int iStepW = GameMath::Round(pTriangle->W.fX * DEPTH_SCALE);
	const int iStepLight = GameMath::Round(pTriangle->Light.fX);

	for(int iLine = iTop; iLine < iBottom; iLine++)
	{
		//Where the middle of the line crosses two of the edges. A pixel belongs to the triangle when its middle is
		//	between them, so that triangles next to each other leave no gaps and draw no pixel twice.
		const float fLine = (float)iLine + 0.5f;
		float fLeft = 0.0f;
		float fRight = 0.0f;
		int iCrossed = 0;
		for(int iEdge = 0; iEdge < 3; iEdge++)
		{
			const int iNext = (iEdge == 2) ? 0 : iEdge + 1;
			const float fY1 = pTriangle->fY[iEdge];
			const float fY2 = pTriangle->fY[iNext];
			if((fY1 <= fLine) != (fY2 <= fLine))
			{
				const float fAt = pTriangle->fX[iEdge] + (pTriangle->fX[iNext] - pTriangle->fX[iEdge]) * (fLine - fY1) / (fY2 - fY1);
				fLeft = (iCrossed == 0 || fAt < fLeft) ? fAt : fLeft;
				fRight = (iCrossed == 0 || fAt > fRight) ? fAt : fRight;
				iCrossed++;
			}
		}
		if(iCrossed < 2 || fRight <= 0.0f || fLeft >= (float)this->iWidth)
		{
			continue;
		}
		int iColumn = (fLeft > 0.5f) ? Ceiling(fLeft - 0.5f) : 0;
		const int iEnd = (fRight < (float)this->iWidth) ? Ceiling(fRight - 0.5f) : this->iWidth;
		if(iColumn >= iEnd)
		{
			continue;
		}

		const float fX = (float)iColumn + 0.5f - pTriangle->fX[0];
		const float fY = fLine - pTriangle->fY[0];
		float fW = pTriangle->W.fStart + pTriangle->W.fX * fX + pTriangle->W.fY * fY;
		int iW = GameMath::Round(fW * DEPTH_SCALE);
		int iLight = GameMath::Round(pTriangle->Light.fStart + pTriangle->Light.fX * fX + pTriangle->Light.fY * fY);
		uint *pPixel = this->pPixels + iLine * this->iWidth + iColumn;
		uint *pDepth = this->pDepth + iLine * this->iWidth + iColumn;

		if(!pTexture)
		{
			for(; iColumn < iEnd; iColumn++, pPixel++, pDepth++)
			{
				if((uint)iW > *pDepth)
				{
					*pDepth = (uint)iW;
					*pPixel = GameMath::Shade(pTriangle->uColor, (uint)iLight >> 8);
				}
				iW += iStepW;
				iLight += iStepLight;
			}
			continue;
		}

		float fU = pTriangle->U.fStart + pTriangle->U.fX * fX + pTriangle->U.fY * fY;
		float fV = pTriangle->V.fStart + pTriangle->V.fX * fX + pTriangle->V.fY * fY;
		float fDistance = 1.0f / fW;
		int iU = GameMath::Round(fU * fDistance);
		int iV = GameMath::Round(fV * fDistance);
		while(iColumn < iEnd)
		{
			const int iPixels = (iEnd - iColumn < SPAN_PIXELS) ? iEnd - iColumn : SPAN_PIXELS;
			fW += pTriangle->W.fX * (float)iPixels;
			fU += pTriangle->U.fX * (float)iPixels;
			fV += pTriangle->V.fX * (float)iPixels;
			//The pixel after the last one can be past the edge, where the distance makes no sense anymore.
			fDistance = (fW > 0.0001f) ? 1.0f / fW : fDistance;
			const int iNextU = GameMath::Round(fU * fDistance);
			const int iNextV = GameMath::Round(fV * fDistance);
			const int iStepU = (iPixels == SPAN_PIXELS) ? (iNextU - iU) / SPAN_PIXELS : (iNextU - iU) / iPixels;
			const int iStepV = (iPixels == SPAN_PIXELS) ? (iNextV - iV) / SPAN_PIXELS : (iNextV - iV) / iPixels;
			for(int iPixel = 0; iPixel < iPixels; iPixel++, pPixel++, pDepth++)
			{
				if((uint)iW > *pDepth)
				{
					*pDepth = (uint)iW;
					const uint uTexel = pTexels[((((uint)iV >> 16) & uMaskY) << uWidthBits) + (((uint)iU >> 16) & uMaskX)];
					*pPixel = GameMath::Shade(uTexel, (uint)iLight >> 8);
				}
				iW += iStepW;
				iLight += iStepLight;
				iU += iStepU;
				iV += iStepV;
			}
			iU = iNextU;
			iV = iNextV;
			iColumn += iPixels;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
