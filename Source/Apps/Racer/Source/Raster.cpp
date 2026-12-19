////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RASTER_CPP_
#define _RACER_RASTER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Raster.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")
#pragma GCC target ("sse2,fpmath=sse")
#define _MM_MALLOC_H_INCLUDED		//No library with that here.
#include <emmintrin.h>

#include "../../../Common/STDLib.H"
#include "Raster.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_TRIANGLES	48000
#define BAND_HEIGHT		16
#define BLOCK			16		//Pixels. Between them, the place in the texture is right, inside it changes evenly.
#define NEAREST			0.25f

#define OUT_NEAR		1
#define OUT_LEFT		2
#define OUT_RIGHT		4
#define OUT_TOP			8
#define OUT_BOTTOM		16

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MipTexture::MipTexture(void)
{
	this->pMemory = NULL;
	this->iWidth = this->iHeight = this->iLevels = 0;
}

MipTexture::~MipTexture(void)
{
	free(this->pMemory);
}

//The middle of four pixels. Those that can not be seen do not count for the color.
static uint MixFour(uint uA, uint uB, uint uC, uint uD)
{
	const uint uPixels[4] = { uA, uB, uC, uD };
	uint uAlpha = 0, uRed = 0, uGreen = 0, uBlue = 0;
	for(int iPixel = 0; iPixel < 4; iPixel++)
	{
		const uint uWeight = uPixels[iPixel] >> 24;
		uAlpha += uWeight;
		uRed += ((uPixels[iPixel] >> 16) & 255) * uWeight;
		uGreen += ((uPixels[iPixel] >> 8) & 255) * uWeight;
		uBlue += (uPixels[iPixel] & 255) * uWeight;
	}
	if(!uAlpha)
	{
		return uA & 0x00FFFFFFul;
	}
	return (((uAlpha + 2) / 4) << 24) | ((uRed / uAlpha) << 16) | ((uGreen / uAlpha) << 8) | (uBlue / uAlpha);
}

bool MipTexture::Create(const uint *pPixels, int iWidth, int iHeight, bool bRepeat)
{
	free(this->pMemory);
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	int iSize = 0;
	this->iLevels = 0;
	for(int iW = iWidth, iH = iHeight; this->iLevels < MIP_LEVELS; iW = (iW > 1) ? iW / 2 : 1, iH = (iH > 1) ? iH / 2 : 1)
	{
		iSize += (iW + 1) * (iH + 1);
		this->iLevels++;
		if(iW == 1 && iH == 1)
		{
			break;
		}
	}
	this->pMemory = (uint *)malloc(iSize * sizeof(uint));
	if(!this->pMemory)
	{
		this->iLevels = 0;
		return false;
	}
	uint *pOut = this->pMemory;
	int iW = iWidth;
	int iH = iHeight;
	for(int iLevel = 0; iLevel < this->iLevels; iLevel++)
	{
		this->pLevels[iLevel] = pOut;
		for(int iY = 0; iY < iH; iY++)
		{
			for(int iX = 0; iX < iW; iX++)
			{
				if(iLevel == 0)
				{
					pOut[iY * (iW + 1) + iX] = pPixels[iY * iW + iX];
				}
				else{
					//The level before has these sizes, or the same when it is down to 1.
					const int iFromW = GameMath::Max(iWidth >> (iLevel - 1), 1);
					const int iFromH = GameMath::Max(iHeight >> (iLevel - 1), 1);
					const uint *pFrom = this->pLevels[iLevel - 1];
					const int iLeft = (iFromW > 1) ? iX * 2 : 0;
					const int iTop = (iFromH > 1) ? iY * 2 : 0;
					const int iRight = (iFromW > 1) ? iLeft + 1 : 0;
					const int iBottom = (iFromH > 1) ? iTop + 1 : 0;
					pOut[iY * (iW + 1) + iX] = MixFour(pFrom[iTop * (iFromW + 1) + iLeft], pFrom[iTop * (iFromW + 1) + iRight],
						pFrom[iBottom * (iFromW + 1) + iLeft], pFrom[iBottom * (iFromW + 1) + iRight]);
				}
			}
			pOut[iY * (iW + 1) + iW] = pOut[iY * (iW + 1) + (bRepeat ? 0 : iW - 1)];
		}
		memcpy(&pOut[iH * (iW + 1)], &pOut[(bRepeat ? 0 : iH - 1) * (iW + 1)], (iW + 1) * sizeof(uint));
		pOut += (iW + 1) * (iH + 1);
		iW = GameMath::Max(iW / 2, 1);
		iH = GameMath::Max(iH / 2, 1);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Raster::Raster(void)
{
	this->pPixels = NULL;
	this->pDepth = NULL;
	this->iDepthSize = 0;
	this->iWidth = this->iHeight = 0;
	this->iSolid = this->iOther = 0;
	this->pTriangles = (TRIANGLE *)malloc(MAX_TRIANGLES * sizeof(TRIANGLE));
	this->SetFog(0, 1000.0f);
}

Raster::~Raster(void)
{
	free(this->pTriangles);
	free(this->pDepth);
}

void Raster::Begin(uint *pPixels, int iWidth, int iHeight)
{
	this->pPixels = pPixels;
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	this->iSolid = this->iOther = 0;
	if(iWidth * iHeight != this->iDepthSize)
	{
		free(this->pDepth);
		this->iDepthSize = iWidth * iHeight;
		this->pDepth = (float *)malloc(this->iDepthSize * sizeof(float));
	}
}

void Raster::SetCamera(const Vector3 &vPlace, float fYaw, float fPitch, float fRoll, float fFieldOfView)
{
	const float fYawSin = GameMath::Sin(fYaw), fYawCos = GameMath::Cos(fYaw);
	const float fPitchSin = GameMath::Sin(fPitch), fPitchCos = GameMath::Cos(fPitch);
	const float fRollSin = GameMath::Sin(fRoll), fRollCos = GameMath::Cos(fRoll);
	this->vCamera = vPlace;
	this->vForward = Vector3(fYawSin * fPitchCos, fPitchSin, fYawCos * fPitchCos);
	const Vector3 vFlatRight(fYawCos, 0.0f, -fYawSin);
	const Vector3 vFlatUp(-fYawSin * fPitchSin, fPitchCos, -fYawCos * fPitchSin);
	this->vRight = vFlatRight * fRollCos - vFlatUp * fRollSin;
	this->vUp = vFlatUp * fRollCos + vFlatRight * fRollSin;
	this->fZoom = (float)this->iWidth * 0.5f / GameMath::Tan(fFieldOfView * 0.5f);
	this->fSideX = (float)this->iWidth * 0.5f / this->fZoom;
	this->fSideY = (float)this->iHeight * 0.5f / this->fZoom;
}

//Thin near the camera: it grows with the square of the distance.
void Raster::SetFog(uint uColor, float fHalf)
{
	this->uFogColor = uColor;
	this->fFogScale = 256.0f / (fHalf * 4.0f);
	for(int iStep = 0; iStep < 256; iStep++)
	{
		const float fPart = (float)iStep / 64.0f;		//1 is fHalf.
		const float fClear = 1.0f / (1.0f + fPart * fPart * (0.6f + 0.4f * fPart));
		this->iFog[iStep] = (short)((1.0f - fClear) * 128.0f);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where a point from the camera is on the screen.
void Raster::Place(RASTERPOINT *pPoint) const
{
	pPoint->uOutside = OUT_NEAR;
	if(pPoint->fZ >= NEAREST)
	{
		pPoint->fW = 1.0f / pPoint->fZ;
		pPoint->fScreenX = (float)this->iWidth * 0.5f + pPoint->fX * this->fZoom * pPoint->fW;
		pPoint->fScreenY = (float)this->iHeight * 0.5f - pPoint->fY * this->fZoom * pPoint->fW;
		pPoint->uOutside = ((pPoint->fScreenX < 0.0f) ? OUT_LEFT : 0) | ((pPoint->fScreenX > (float)this->iWidth) ? OUT_RIGHT : 0)
			| ((pPoint->fScreenY < 0.0f) ? OUT_TOP : 0) | ((pPoint->fScreenY > (float)this->iHeight) ? OUT_BOTTOM : 0);
	}
}

void Raster::SetPoint(RASTERPOINT *pOut, const Vector3 &vWorld, float fU, float fV, float fRed, float fGreen, float fBlue, float fAlpha) const
{
	const Vector3 vFrom = vWorld - this->vCamera;
	pOut->fX = vFrom.Dot(this->vRight);
	pOut->fY = vFrom.Dot(this->vUp);
	pOut->fZ = vFrom.Dot(this->vForward);
	pOut->fU = fU;
	pOut->fV = fV;
	pOut->fLight[0] = fBlue;
	pOut->fLight[1] = fGreen;
	pOut->fLight[2] = fRed;
	pOut->fLight[3] = fAlpha;
	this->Place(pOut);
}

bool Raster::Project(const Vector3 &vWorld, int *pX, int *pY) const
{
	RASTERPOINT Point;
	this->SetPoint(&Point, vWorld, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	if(Point.uOutside)
	{
		return false;
	}
	*pX = GameMath::Min((int)Point.fScreenX, this->iWidth - 1);
	*pY = GameMath::Min((int)Point.fScreenY, this->iHeight - 1);
	return true;
}

bool Raster::IsVisible(const Vector3 &vCenter, float fRadius) const
{
	const Vector3 vFrom = vCenter - this->vCamera;
	const float fAhead = vFrom.Dot(this->vForward);
	if(fAhead < -fRadius)
	{
		return false;
	}
	//The sides of what is seen are not at a right angle to the camera: 1.5 is enough for all fields of view of the game.
	return GameMath::Abs(vFrom.Dot(this->vRight)) < fAhead * this->fSideX + fRadius * 1.5f
		&& GameMath::Abs(vFrom.Dot(this->vUp)) < fAhead * this->fSideY + fRadius * 1.5f;
}

void Raster::Triangle(const RASTERPOINT *pA, const RASTERPOINT *pB, const RASTERPOINT *pC, const MipTexture *pTexture, int iMode,
	float fBias, bool bFog)
{
	if(pA->uOutside & pB->uOutside & pC->uOutside)
	{
		return;
	}
	if(!((pA->uOutside | pB->uOutside | pC->uOutside) & OUT_NEAR))
	{
		this->AddTriangle(pA, pB, pC, pTexture, iMode, fBias, bFog);
		return;
	}
	//A part of it is behind the camera: cut that off, which leaves three or four corners.
	const RASTERPOINT *pIn[3] = { pA, pB, pC };
	RASTERPOINT Out[4];
	int iOut = 0;
	for(int iCorner = 0; iCorner < 3; iCorner++)
	{
		const RASTERPOINT *pFrom = pIn[iCorner];
		const RASTERPOINT *pTo = pIn[(iCorner + 1) % 3];
		if(pFrom->fZ >= NEAREST)
		{
			Out[iOut++] = *pFrom;
		}
		if((pFrom->fZ >= NEAREST) != (pTo->fZ >= NEAREST))
		{
			const float fPart = (NEAREST - pFrom->fZ) / (pTo->fZ - pFrom->fZ);
			const float *pFromValues = &pFrom->fX;
			const float *pToValues = &pTo->fX;
			float *pValues = &Out[iOut].fX;
			for(int iValue = 0; iValue < 9; iValue++)	//Up to the light.
			{
				pValues[iValue] = pFromValues[iValue] + (pToValues[iValue] - pFromValues[iValue]) * fPart;
			}
			Out[iOut].fZ = NEAREST;
			this->Place(&Out[iOut++]);
		}
	}
	for(int iCorner = 2; iCorner < iOut; iCorner++)
	{
		this->AddTriangle(&Out[0], &Out[iCorner - 1], &Out[iCorner], pTexture, iMode, fBias, bFog);
	}
}

void Raster::Quad(const RASTERPOINT *pA, const RASTERPOINT *pB, const RASTERPOINT *pC, const RASTERPOINT *pD, const MipTexture *pTexture,
	int iMode, float fBias, bool bFog)
{
	this->Triangle(pA, pB, pC, pTexture, iMode, fBias, bFog);
	this->Triangle(pA, pC, pD, pTexture, iMode, fBias, bFog);
}

void Raster::Sprite(const Vector3 &vPlace, float fWidth, float fHeight, const MipTexture *pTexture, int iMode, float fRed, float fGreen,
	float fBlue, float fAlpha, bool bFog)
{
	RASTERPOINT Points[4];
	this->SetPoint(&Points[0], vPlace, 0.0f, 0.0f, fRed, fGreen, fBlue, fAlpha);
	const float fX = Points[0].fX;
	const float fY = Points[0].fY;
	if(Points[0].uOutside & OUT_NEAR)
	{
		return;
	}
	for(int iCorner = 0; iCorner < 4; iCorner++)
	{
		const bool bRight = iCorner == 1 || iCorner == 2;
		const bool bBottom = iCorner >= 2;
		Points[iCorner] = Points[0];
		Points[iCorner].fX = fX + (bRight ? fWidth : -fWidth) * 0.5f;
		Points[iCorner].fY = fY + (bBottom ? -fHeight : fHeight) * 0.5f;
		//Not up to the edge: the other side of the texture would show there.
		Points[iCorner].fU = bRight ? 0.99f : 0.01f;
		Points[iCorner].fV = bBottom ? 0.99f : 0.01f;
		this->Place(&Points[iCorner]);
	}
	this->Quad(&Points[0], &Points[1], &Points[2], &Points[3], pTexture, iMode, 1.0f, bFog);
}

//All corners are in front of the camera.
void Raster::AddTriangle(const RASTERPOINT *pA, const RASTERPOINT *pB, const RASTERPOINT *pC, const MipTexture *pTexture, int iMode,
	float fBias, bool bFog)
{
	const RASTERPOINT *pSwap;
	if(pB->fScreenY < pA->fScreenY) { pSwap = pA; pA = pB; pB = pSwap; }
	if(pC->fScreenY < pA->fScreenY) { pSwap = pA; pA = pC; pC = pSwap; }
	if(pC->fScreenY < pB->fScreenY) { pSwap = pB; pB = pC; pC = pSwap; }
	//A pixel belongs to it when its middle is inside.
	if(pC->fScreenY < 0.5f || pA->fScreenY > (float)this->iHeight - 0.5f || this->iSolid + this->iOther >= MAX_TRIANGLES || !this->pTriangles)
	{
		return;
	}
	const int iTop = (pA->fScreenY > 0.5f) ? (int)(pA->fScreenY + 0.4999f) : 0;
	const int iBottom = (pC->fScreenY < (float)this->iHeight) ? (int)(pC->fScreenY + 0.4999f) : this->iHeight;
	const float fBx = pB->fScreenX - pA->fScreenX, fBy = pB->fScreenY - pA->fScreenY;
	const float fCx = pC->fScreenX - pA->fScreenX, fCy = pC->fScreenY - pA->fScreenY;
	const float fArea = fBx * fCy - fCx * fBy;
	if(iTop >= iBottom || GameMath::Abs(fArea) < 0.01f)
	{
		return;
	}

	TRIANGLE *pOut = (iMode == RASTER_SOLID) ? &this->pTriangles[this->iSolid++] : &this->pTriangles[MAX_TRIANGLES - 1 - this->iOther++];
	pOut->iTop = iTop;
	pOut->iBottom = iBottom;
	pOut->iMode = iMode;
	pOut->bFog = bFog;
	pOut->fBias = fBias;
	pOut->pTexture = pTexture;
	pOut->fX = pA->fScreenX;
	pOut->fY = pA->fScreenY;
	pOut->fCornerX[0] = pA->fScreenX; pOut->fCornerX[1] = pB->fScreenX; pOut->fCornerX[2] = pC->fScreenX;
	pOut->fCornerY[0] = pA->fScreenY; pOut->fCornerY[1] = pB->fScreenY; pOut->fCornerY[2] = pC->fScreenY;
	pOut->fSlopeLong = fCx / fCy;
	pOut->fSlopeTop = (fBy > 0.0001f) ? fBx / fBy : 0.0f;
	pOut->fSlopeBottom = (fCy - fBy > 0.0001f) ? (fCx - fBx) / (fCy - fBy) : 0.0f;

	const __m128 vScale = _mm_set1_ps(1.0f / fArea);
	const __m128 vBx = _mm_set1_ps(fBx), vBy = _mm_set1_ps(fBy), vCx = _mm_set1_ps(fCx), vCy = _mm_set1_ps(fCy);
	for(int iSet = 0; iSet < 2; iSet++)
	{
		__m128 vA, vB, vC;
		if(iSet == 0)
		{
			vA = _mm_set_ps(0.0f, pA->fV * pA->fW, pA->fU * pA->fW, pA->fW);
			vB = _mm_set_ps(0.0f, pB->fV * pB->fW, pB->fU * pB->fW, pB->fW);
			vC = _mm_set_ps(0.0f, pC->fV * pC->fW, pC->fU * pC->fW, pC->fW);
		}
		else{
			vA = _mm_mul_ps(_mm_loadu_ps(pA->fLight), _mm_set1_ps(pA->fW));
			vB = _mm_mul_ps(_mm_loadu_ps(pB->fLight), _mm_set1_ps(pB->fW));
			vC = _mm_mul_ps(_mm_loadu_ps(pC->fLight), _mm_set1_ps(pC->fW));
		}
		const __m128 vAB = _mm_sub_ps(vB, vA);
		const __m128 vAC = _mm_sub_ps(vC, vA);
		_mm_storeu_ps(iSet ? pOut->fLight : pOut->fPlace, vA);
		_mm_storeu_ps(iSet ? pOut->fLightX : pOut->fPlaceX, _mm_mul_ps(_mm_sub_ps(_mm_mul_ps(vAB, vCy), _mm_mul_ps(vAC, vBy)), vScale));
		_mm_storeu_ps(iSet ? pOut->fLightY : pOut->fPlaceY, _mm_mul_ps(_mm_sub_ps(_mm_mul_ps(vAC, vBx), _mm_mul_ps(vAB, vCx)), vScale));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//TEMP
float gTimes[8];
uint gMark[2];
static uint Micro(void) { uint uLow, uHigh; __asm__ __volatile__ ("rdtsc" : "=a"(uLow), "=d"(uHigh)); return (uLow >> 11) | (uHigh << 21); }
void TimeFrom(void) { gMark[0] = Micro(); }
void TimeTo(int i) { const uint uNow = Micro(); gTimes[i] += ((float)(int)(uNow - gMark[0]) - gTimes[i]) * 0.05f; gMark[0] = uNow; }
struct BANDSTAT { uint uStack; uint uFirst; uint uLast; uint uBusy; uint uBands; } gStats[8], gShown[8];
uint gRunFrom, gRunLength;
volatile uint gStatLock;
static void BandStat(uint uFrom, uint uTo)
{
	const uint uStack = (uint)__builtin_frame_address(0) >> 16;
	while(__sync_lock_test_and_set(&gStatLock, 1)) { }
	for(int i = 0; i < 8; i++)
	{
		if(gStats[i].uStack == uStack || gStats[i].uStack == 0)
		{
			if(!gStats[i].uStack) { gStats[i].uStack = uStack; gStats[i].uFirst = uFrom; }
			gStats[i].uLast = uTo; gStats[i].uBusy += uTo - uFrom; gStats[i].uBands++;
			break;
		}
	}
	__sync_lock_release(&gStatLock);
}
//TEMP END
__attribute__((force_align_arg_pointer)) void Raster::DrawBandTimed(void *p, int i) { const uint u = Micro(); DrawBand(p, i); if(((Raster *)p)->iWidth > 400) BandStat(u, Micro()); }	//TEMP
void Raster::End(WorkerPool *pPool)
{
	TimeTo((this->iWidth > 400) ? 0 : 2);
	if(this->iWidth > 400) { memset(gStats, 0, sizeof(gStats)); gRunFrom = Micro(); }	//TEMP
	pPool->Run(DrawBandTimed, this, (this->iHeight + BAND_HEIGHT - 1) / BAND_HEIGHT);	//TEMP
	if(this->iWidth > 400) { gRunLength = Micro() - gRunFrom; memcpy(gShown, gStats, sizeof(gStats)); for(int i = 0; i < 8; i++) { gShown[i].uFirst -= gRunFrom; gShown[i].uLast -= gRunFrom; } }	//TEMP
	TimeTo((this->iWidth > 400) ? 1 : 3);
}

//The part of the picture that one thread draws at a time. It aligns the stack itself, SSE needs that and the kernel does not
//	do it for a new thread.
__attribute__((force_align_arg_pointer)) void Raster::DrawBand(void *pContext, int iBand)
{
	Raster *pThis = (Raster *)pContext;
	const int iFirst = iBand * BAND_HEIGHT;
	const int iLast = GameMath::Min(iFirst + BAND_HEIGHT, pThis->iHeight);
	memset(&pThis->pDepth[iFirst * pThis->iWidth], 0, (iLast - iFirst) * pThis->iWidth * sizeof(float));
	for(int iTriangle = 0; iTriangle < pThis->iSolid; iTriangle++)
	{
		const TRIANGLE *pTriangle = &pThis->pTriangles[iTriangle];
		if(pTriangle->iTop < iLast && pTriangle->iBottom > iFirst)
		{
			pThis->Fill<RASTER_SOLID>(pTriangle, iFirst, iLast);
		}
	}
	for(int iTriangle = 0; iTriangle < pThis->iOther; iTriangle++)
	{
		const TRIANGLE *pTriangle = &pThis->pTriangles[MAX_TRIANGLES - 1 - iTriangle];
		if(pTriangle->iTop < iLast && pTriangle->iBottom > iFirst)
		{
			switch(pTriangle->iMode)
			{
				case RASTER_CUT: pThis->Fill<RASTER_CUT>(pTriangle, iFirst, iLast); break;
				case RASTER_BLEND: pThis->Fill<RASTER_BLEND>(pTriangle, iFirst, iLast); break;
				default: pThis->Fill<RASTER_ADD>(pTriangle, iFirst, iLast); break;
			}
		}
	}
}

//Like the cast to int, without changing how the CPU rounds.
static GAME_INLINE int ToInt(float fValue)
{
	return _mm_cvttss_si32(_mm_set_ss(fValue));
}

static GAME_INLINE float FloorOf(float fValue)
{
	const float fResult = (float)ToInt(fValue);
	return (fResult > fValue) ? fResult - 1.0f : fResult;
}

//The copy of the texture to use: how many of its pixels there are for one on the screen, as a power of two. Seen at a low angle, like a
//	road far away, that is a lot along it and few across it: somewhere in between is not blurred, and does not flicker much.
static GAME_INLINE int PickLevel(float fAcross, float fDown, int iLevels)
{
	const float fMost = (fAcross > fDown) ? fAcross : fDown;
	const float fLeast = (fAcross > fDown) ? fDown : fAcross;
	const float fSize = (fMost * 0.08f > fLeast) ? fMost * 0.08f : fLeast;
	const int iExponent = (_mm_cvtsi128_si32(_mm_castps_si128(_mm_set_ss(fSize))) >> 23) - 127;
	const int iLevel = (iExponent + 1) >> 1;
	return (iLevel < 0) ? 0 : (iLevel >= iLevels) ? iLevels - 1 : iLevel;
}

//The lines iFirst to iLast - 1 of a triangle.
template <int MODE> void Raster::Fill(const TRIANGLE *pTriangle, int iFirst, int iLast)
{
	const int iTop = (pTriangle->iTop > iFirst) ? pTriangle->iTop : iFirst;
	const int iBottom = (pTriangle->iBottom < iLast) ? pTriangle->iBottom : iLast;
	const MipTexture *pTexture = pTriangle->pTexture;
	const __m128 vPlaceX = _mm_loadu_ps(pTriangle->fPlaceX);
	const __m128 vPlaceY = _mm_loadu_ps(pTriangle->fPlaceY);
	const __m128 vLightX = _mm_loadu_ps(pTriangle->fLightX);
	const __m128 vLightY = _mm_loadu_ps(pTriangle->fLightY);
	const __m128i vZero = _mm_setzero_si128();
	const __m128i vFull = _mm_set1_epi16(255);
	const __m128i vFogColor = _mm_unpacklo_epi8(_mm_cvtsi32_si128((int)this->uFogColor), vZero);
	const float fWx = pTriangle->fPlaceX[0];
	const float fTextureWidth = (float)pTexture->iWidth;
	const float fTextureHeight = (float)pTexture->iHeight;

	for(int iY = iTop; iY < iBottom; iY++)
	{
		const float fLine = (float)iY + 0.5f;
		const float fLong = pTriangle->fCornerX[0] + (fLine - pTriangle->fCornerY[0]) * pTriangle->fSlopeLong;
		const float fOther = (fLine < pTriangle->fCornerY[1])
			? pTriangle->fCornerX[0] + (fLine - pTriangle->fCornerY[0]) * pTriangle->fSlopeTop
			: pTriangle->fCornerX[1] + (fLine - pTriangle->fCornerY[1]) * pTriangle->fSlopeBottom;
		const float fLeft = (fLong < fOther) ? fLong : fOther;
		const float fRight = (fLong < fOther) ? fOther : fLong;
		if(fRight <= 0.5f || fLeft >= (float)this->iWidth)
		{
			continue;
		}
		int iX = (fLeft > 0.5f) ? ToInt(fLeft + 0.49999f) : 0;
		const int iEnd = (fRight < (float)this->iWidth) ? ToInt(fRight + 0.49999f) : this->iWidth;
		if(iX >= iEnd)
		{
			continue;
		}

		uint *pPixel = &this->pPixels[iY * this->iWidth];
		float *pDepth = &this->pDepth[iY * this->iWidth];
		const __m128 vDown = _mm_set1_ps(fLine - pTriangle->fY);
		const __m128 vAcross = _mm_set1_ps((float)iX + 0.5f - pTriangle->fX);
		__m128 vPlace = _mm_add_ps(_mm_loadu_ps(pTriangle->fPlace), _mm_add_ps(_mm_mul_ps(vPlaceX, vAcross), _mm_mul_ps(vPlaceY, vDown)));
		__m128 vLight = _mm_add_ps(_mm_loadu_ps(pTriangle->fLight), _mm_add_ps(_mm_mul_ps(vLightX, vAcross), _mm_mul_ps(vLightY, vDown)));
		float fW = _mm_cvtss_f32(vPlace);
		__m128 vZ = _mm_div_ss(_mm_set_ss(1.0f), vPlace);
		vZ = _mm_shuffle_ps(vZ, vZ, 0);
		__m128 vTexture = _mm_mul_ps(vPlace, vZ);		//1, u, v.
		__m128 vTrueLight = _mm_mul_ps(vLight, vZ);

		while(iX < iEnd)
		{
			const int iCount = (iEnd - iX < BLOCK) ? iEnd - iX : BLOCK;
			//All of it behind something: the next block.
			bool bSeen = false;
			float fTest = fW * pTriangle->fBias;
			const float fTestStep = fWx * pTriangle->fBias;
			for(int iPixel = 0; iPixel < iCount && !bSeen; iPixel++)
			{
				bSeen = fTest >= pDepth[iX + iPixel];
				fTest += fTestStep;
			}

			const __m128 vCount = _mm_set1_ps((float)iCount);
			vPlace = _mm_add_ps(vPlace, _mm_mul_ps(vPlaceX, vCount));
			vLight = _mm_add_ps(vLight, _mm_mul_ps(vLightX, vCount));
			//The last block can end a bit after the triangle. 1 / z would be 0 there for one that goes up to the horizon.
			__m128 vNextZ = _mm_div_ss(_mm_set_ss(1.0f), _mm_max_ss(vPlace, _mm_set_ss(0.00002f)));
			vNextZ = _mm_shuffle_ps(vNextZ, vNextZ, 0);
			const __m128 vNextTexture = _mm_mul_ps(vPlace, vNextZ);
			const __m128 vNextLight = _mm_mul_ps(vLight, vNextZ);
			if(bSeen)
			{
				const __m128 vPart = _mm_div_ps(_mm_set1_ps(1.0f), vCount);
				float fPlaces[4], fSteps[4], fDowns[4];
				const __m128 vStep = _mm_mul_ps(_mm_sub_ps(vNextTexture, vTexture), vPart);
				_mm_storeu_ps(fPlaces, vTexture);
				_mm_storeu_ps(fSteps, vStep);
				_mm_storeu_ps(fDowns, _mm_mul_ps(_mm_sub_ps(vPlaceY, _mm_mul_ps(vTexture, _mm_shuffle_ps(vPlaceY, vPlaceY, 0))), vZ));
				const float fStepU = fSteps[1] * fTextureWidth, fStepV = fSteps[2] * fTextureHeight;
				const float fDownU = fDowns[1] * fTextureWidth, fDownV = fDowns[2] * fTextureHeight;
				const int iLevel = PickLevel(fStepU * fStepU + fStepV * fStepV, fDownU * fDownU + fDownV * fDownV, pTexture->iLevels);
				const int iWidth = (pTexture->iWidth >> iLevel) ? pTexture->iWidth >> iLevel : 1;
				const int iHeight = (pTexture->iHeight >> iLevel) ? pTexture->iHeight >> iLevel : 1;
				const uint *pTexels = pTexture->pLevels[iLevel];

				//In 1/65536 pixels of that copy, from the start of the one that the block starts in: else the numbers get too large. Half
				//	a pixel back, because the color of a pixel is right in its middle.
				const float fU = fPlaces[1] - FloorOf(fPlaces[1]);
				const float fV = fPlaces[2] - FloorOf(fPlaces[2]);
				int iU = ToInt(fU * (float)iWidth * 65536.0f) - 32768;
				int iV = ToInt(fV * (float)iHeight * 65536.0f) - 32768;
				const int iStepU = ToInt(fSteps[1] * (float)iWidth * 65536.0f);
				const int iStepV = ToInt(fSteps[2] * (float)iHeight * 65536.0f);

				//2048 is 1.
				const __m128 vLightScale = _mm_set1_ps(2048.0f);
				const __m128 vLightMost = _mm_set1_ps(15.0f);
				const __m128 vFrom = _mm_min_ps(vTrueLight, vLightMost);
				const __m128 vTo = _mm_min_ps(vNextLight, vLightMost);
				__m128i vShade = _mm_packs_epi32(_mm_cvttps_epi32(_mm_mul_ps(vFrom, vLightScale)), vZero);
				const __m128i vShadeStep = _mm_packs_epi32(_mm_cvttps_epi32(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(vTo, vFrom), vPart), vLightScale)), vZero);

				int iFog = 0;
				if(pTriangle->bFog)
				{
					const int iStep = ToInt(_mm_cvtss_f32(_mm_add_ss(vZ, vNextZ)) * 0.5f * this->fFogScale);
					iFog = this->iFog[(iStep > 255 || iStep < 0) ? 255 : iStep];
				}
				const __m128i vFog = _mm_set1_epi16((short)iFog);

				for(int iPixel = iX; iPixel < iX + iCount; iPixel++)
				{
					const float fNear = fW * pTriangle->fBias;
					if(fNear >= pDepth[iPixel])
					{
						//Four pixels of the texture: first between the two lines, then between the two that are left.
						const uint *pTexel = &pTexels[((iV >> 16) & (iHeight - 1)) * (iWidth + 1) + ((iU >> 16) & (iWidth - 1))];
						const __m128i vUpper = _mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i *)pTexel), vZero);
						const __m128i vLower = _mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i *)(pTexel + iWidth + 1)), vZero);
						const __m128i vPartV = _mm_set1_epi16((short)((iV >> 9) & 127));
						const __m128i vPartU = _mm_set1_epi16((short)((iU >> 9) & 127));
						const __m128i vBoth = _mm_add_epi16(vUpper, _mm_srai_epi16(_mm_mullo_epi16(_mm_sub_epi16(vLower, vUpper), vPartV), 7));
						const __m128i vSecond = _mm_srli_si128(vBoth, 8);
						__m128i vColor = _mm_add_epi16(vBoth, _mm_srai_epi16(_mm_mullo_epi16(_mm_sub_epi16(vSecond, vBoth), vPartU), 7));

						vColor = _mm_min_epi16(_mm_mulhi_epi16(_mm_slli_epi16(vColor, 5), vShade), vFull);
						const int iAlpha = (MODE == RASTER_SOLID) ? 255 : _mm_extract_epi16(vColor, 3);
						if(MODE == RASTER_ADD)
						{
							//Less of it through the fog, and times alpha.
							const __m128i vStrength = _mm_set1_epi16((short)(((iAlpha + 1) * (128 - iFog)) >> 8));
							const __m128i vAdded = _mm_srai_epi16(_mm_mullo_epi16(vColor, vStrength), 7);
							pPixel[iPixel] = (uint)_mm_cvtsi128_si32(_mm_adds_epu8(_mm_cvtsi32_si128((int)pPixel[iPixel]), _mm_packus_epi16(vAdded, vZero))) & 0x00FFFFFFul;
						}
						else if(MODE == RASTER_SOLID || iAlpha > 6)
						{
							vColor = _mm_add_epi16(vColor, _mm_srai_epi16(_mm_mullo_epi16(_mm_sub_epi16(vFogColor, vColor), vFog), 7));
							if(MODE != RASTER_SOLID)
							{
								const __m128i vBehind = _mm_unpacklo_epi8(_mm_cvtsi32_si128((int)pPixel[iPixel]), vZero);
								const __m128i vAlpha = _mm_set1_epi16((short)((iAlpha + 1) >> 1));
								vColor = _mm_add_epi16(vBehind, _mm_srai_epi16(_mm_mullo_epi16(_mm_sub_epi16(vColor, vBehind), vAlpha), 7));
							}
							pPixel[iPixel] = (uint)_mm_cvtsi128_si32(_mm_packus_epi16(vColor, vZero)) & 0x00FFFFFFul;
							if(MODE == RASTER_SOLID || (MODE == RASTER_CUT && iAlpha > 100))
							{
								pDepth[iPixel] = fNear;
							}
						}
					}
					fW += fWx;
					iU += iStepU;
					iV += iStepV;
					vShade = _mm_add_epi16(vShade, vShadeStep);
				}
			}
			else{
				fW += fWx * (float)iCount;
			}
			iX += iCount;
			vZ = vNextZ;
			vTexture = vNextTexture;
			vTrueLight = vNextLight;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
