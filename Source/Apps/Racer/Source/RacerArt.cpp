////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERART_CPP_
#define _RACER_RACERART_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RacerArt.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")
#pragma GCC target ("sse2,fpmath=sse")

#include "../../../Common/STDLib.H"
#include "../../../Common/Forms/Forms.h"
#include "RacerArt.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const THEME gThemes[THEME_COUNT] = {
	{ "Lakeside", "A fast course around a lake, in the morning", false, 2.3f, 0.62f, { 0.95f, 0.90f, 0.78f }, { 0.42f, 0.47f, 0.56f },
		RGB(44, 104, 190), RGB(186, 210, 230), RGB(178, 202, 222), 620.0f, RGB(255, 255, 255) },
	{ "Red Canyon", "Up and down between the rocks, at sunset", false, -0.9f, 0.20f, { 1.30f, 0.82f, 0.48f }, { 0.46f, 0.37f, 0.42f },
		RGB(52, 56, 120), RGB(250, 160, 92), RGB(226, 148, 104), 560.0f, RGB(255, 230, 190) },
	{ "Midnight City", "Between the towers, by the light of the lamps", true, 0.8f, 0.55f, { 0.10f, 0.12f, 0.20f }, { 0.15f, 0.16f, 0.25f },
		RGB(6, 8, 24), RGB(54, 40, 72), RGB(30, 26, 48), 420.0f, RGB(160, 200, 255) }
};

const THEME *RacerArt::Theme(int iTheme)
{
	return &gThemes[iTheme];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Noise and colors.

static GAME_INLINE int FloorOf(float fValue)
{
	const int iResult = (int)fValue;
	return ((float)iResult > fValue) ? iResult - 1 : iResult;
}

//The height at a whole place, always the same one.
static GAME_INLINE float NoiseAt(int iX, int iY, int iPeriod, uint uSeed)
{
	if(iPeriod)
	{
		iX = ((iX % iPeriod) + iPeriod) % iPeriod;
		iY = ((iY % iPeriod) + iPeriod) % iPeriod;
	}
	uint uHash = (uint)iX * 374761393ul + (uint)iY * 668265263ul + uSeed * 1274126177ul;
	uHash = (uHash ^ (uHash >> 13)) * 1274126177ul;
	uHash ^= uHash >> 16;
	return (float)(int)(uHash & 0xFFFF) / 32767.5f - 1.0f;
}

float RacerArt::Noise(float fX, float fY, int iPeriod, uint uSeed)
{
	const int iX = FloorOf(fX);
	const int iY = FloorOf(fY);
	float fPartX = fX - (float)iX;
	float fPartY = fY - (float)iY;
	fPartX = fPartX * fPartX * (3.0f - 2.0f * fPartX);
	fPartY = fPartY * fPartY * (3.0f - 2.0f * fPartY);
	const float fUpper = NoiseAt(iX, iY, iPeriod, uSeed) * (1.0f - fPartX) + NoiseAt(iX + 1, iY, iPeriod, uSeed) * fPartX;
	const float fLower = NoiseAt(iX, iY + 1, iPeriod, uSeed) * (1.0f - fPartX) + NoiseAt(iX + 1, iY + 1, iPeriod, uSeed) * fPartX;
	return fUpper * (1.0f - fPartY) + fLower * fPartY;
}

float RacerArt::Clouds(float fX, float fY, int iOctaves, int iPeriod, uint uSeed)
{
	float fSum = 0.0f;
	float fSize = 0.5f;
	for(int iOctave = 0; iOctave < iOctaves; iOctave++)
	{
		fSum += Noise(fX, fY, iPeriod, uSeed + (uint)iOctave) * fSize;
		fX *= 2.0f;
		fY *= 2.0f;
		iPeriod *= 2;
		fSize *= 0.5f;
	}
	return fSum;
}

//0 to 255 each, what is outside is cut off.
static uint Color(float fRed, float fGreen, float fBlue, int iAlpha = 255)
{
	return ((uint)iAlpha << 24) | ((uint)GameMath::Clamp((int)fRed, 0, 255) << 16) | ((uint)GameMath::Clamp((int)fGreen, 0, 255) << 8)
		| (uint)GameMath::Clamp((int)fBlue, 0, 255);
}

static uint Scale(uint uColor, float fLight, int iAlpha = 255)
{
	return Color((float)(int)((uColor >> 16) & 255) * fLight, (float)(int)((uColor >> 8) & 255) * fLight, (float)(int)(uColor & 255) * fLight, iAlpha);
}

static uint Mix(uint uFrom, uint uTo, float fPart)
{
	return GameMath::MixColors(uFrom, uTo, (uint)(GameMath::Clamp(fPart, 0.0f, 1.0f) * 256.0f)) | 0xFF000000ul;
}

static float Smooth(float fFrom, float fTo, float fValue)
{
	const float fPart = GameMath::Clamp((fValue - fFrom) / (fTo - fFrom), 0.0f, 1.0f);
	return fPart * fPart * (3.0f - 2.0f * fPart);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint *RacerArt::Canvas(int iWidth, int iHeight)
{
	this->iCanvasWidth = iWidth;
	this->iCanvasHeight = iHeight;
	memset(this->pCanvas, 0, iWidth * iHeight * sizeof(uint));
	return this->pCanvas;
}

bool RacerArt::Finish(int iTexture, bool bRepeat)
{
	this->bFailed = !this->Textures[iTexture].Create(this->pCanvas, this->iCanvasWidth, this->iCanvasHeight, bRepeat) || this->bFailed;
	return !this->bFailed;
}

bool RacerArt::Create(int iTheme)
{
	const THEME *pTheme = Theme(iTheme);
	this->bFailed = false;
	this->pCanvas = (uint *)malloc(2048 * 256 * sizeof(uint));
	if(!this->pCanvas)
	{
		return false;
	}
	uint *pWhite = this->Canvas(4, 4);
	memset(pWhite, 255, 16 * sizeof(uint));
	this->Finish(TEXTURE_WHITE);
	this->MakeGround(pTheme, iTheme);
	this->MakeRoad(iTheme);
	this->MakeWalls();
	this->MakeSigns();
	this->MakeHouses();
	this->MakeTrees(iTheme);
	this->MakeSky(pTheme, iTheme);
	this->MakeEffects(pTheme);
	free(this->pCanvas);
	this->pCanvas = NULL;
	return !this->bFailed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Grass, sand or the pavement of a city, then the rock of the steep places.
void RacerArt::MakeGround(const THEME *pTheme, int iTheme)
{
	static const uint gGround[THEME_COUNT][2] = { { RGB(64, 104, 34), RGB(122, 148, 62) }, { RGB(176, 110, 66), RGB(214, 154, 98) }, { RGB(84, 88, 92), RGB(112, 114, 118) } };
	static const uint gRock[THEME_COUNT][2] = { { RGB(92, 88, 78), RGB(146, 140, 126) }, { RGB(128, 62, 38), RGB(206, 122, 76) }, { RGB(70, 72, 78), RGB(110, 112, 118) } };
	uint *pOut = this->Canvas(256, 256);
	for(int iY = 0; iY < 256; iY++)
	{
		for(int iX = 0; iX < 256; iX++)
		{
			const float fX = (float)iX / 256.0f;
			const float fY = (float)iY / 256.0f;
			const float fLarge = Clouds(fX * 8.0f, fY * 8.0f, 3, 8, 1);
			const float fFine = Noise(fX * 128.0f, fY * 64.0f, 64, 7) * ((iTheme == THEME_LAKE) ? 0.34f : 0.14f);
			float fLight = 1.0f + fFine * 0.8f;
			if(iTheme == THEME_CITY && ((iX & 63) < 2 || (iY & 63) < 2))
			{
				fLight *= 0.62f;	//Between the plates.
			}
			*pOut++ = Scale(Mix(gGround[iTheme][0], gGround[iTheme][1], 0.5f + fLarge * 0.7f + fFine), fLight);
		}
	}
	this->Finish(TEXTURE_GROUND);

	pOut = this->Canvas(256, 256);
	for(int iY = 0; iY < 256; iY++)
	{
		for(int iX = 0; iX < 256; iX++)
		{
			const float fX = (float)iX / 256.0f;
			const float fY = (float)iY / 256.0f;
			//Layers that are bent a bit, with cracks.
			const float fBend = Clouds(fX * 4.0f, fY * 4.0f, 4, 4, 21);
			const float fLayer = Noise(0.5f, fY * 16.0f + fBend * 2.0f, 16, 5);
			const float fCrack = GameMath::Abs(Clouds(fX * 8.0f, fY * 8.0f, 4, 8, 33));
			*pOut++ = Scale(Mix(gRock[iTheme][0], gRock[iTheme][1], 0.5f + fLayer * 0.5f + fBend * 0.4f), 0.70f + GameMath::Min(fCrack * 4.0f, 0.4f));
		}
	}
	this->Finish(TEXTURE_ROCK);

	pOut = this->Canvas(128, 128);
	for(int iY = 0; iY < 128; iY++)
	{
		for(int iX = 0; iX < 128; iX++)
		{
			const float fWave = Clouds((float)iX / 8.0f, (float)iY / 16.0f, 4, 8, 70) + Clouds((float)iX / 32.0f, (float)iY / 16.0f, 3, 4, 90);
			const float fSparkle = GameMath::Max(fWave - 0.45f, 0.0f) * 700.0f;
			*pOut++ = Color(38.0f + fWave * 34.0f + fSparkle, 92.0f + fWave * 48.0f + fSparkle, 128.0f + fWave * 52.0f + fSparkle, 226);
		}
	}
	this->Finish(TEXTURE_WATER);
}

//The road from side to side, 16 meters of it, with the lines. Then the kerb.
void RacerArt::MakeRoad(int iTheme)
{
	static const float gBase[THEME_COUNT] = { 96.0f, 104.0f, 74.0f };
	uint *pOut = this->Canvas(512, 512);
	for(int iY = 0; iY < 512; iY++)
	{
		for(int iX = 0; iX < 512; iX++)
		{
			const float fAcross = (float)iX / 512.0f;
			const float fMiddle = GameMath::Abs(fAcross - 0.5f);
			const float fGrain = Noise((float)iX * 0.7f, (float)iY * 0.7f, 0, 3) * 9.0f + NoiseAt(iX, iY, 0, 9) * 9.0f;
			const float fPatch = Clouds(fAcross * 6.0f, (float)iY / 128.0f, 3, 4, 12) * 16.0f;
			//The rubber of the tires, in two tracks at each side of the middle.
			const float fTire = GameMath::Max(0.0f, 1.0f - GameMath::Abs(GameMath::Abs(fMiddle - 0.13f) - 0.055f) * 32.0f) * 15.0f;
			float fValue = gBase[iTheme] + fGrain + fPatch - fTire;
			uint uColor = Color(fValue, fValue, fValue * 1.03f);
			const float fWear = Clouds((float)iX / 16.0f, (float)iY / 16.0f, 3, 32, 44);
			const bool bEdge = fMiddle > 0.468f && fMiddle < 0.484f;
			const bool bDash = fMiddle < 0.0075f && (iY & 255) < 110;
			if((bEdge || bDash) && fWear > -0.35f)
			{
				fValue = 205.0f + fGrain * 1.5f + fWear * 40.0f;
				uColor = (bDash && iTheme == THEME_CANYON) ? Color(fValue, fValue * 0.76f, 60.0f) : Color(fValue, fValue, fValue);
			}
			*pOut++ = uColor;
		}
	}
	this->Finish(TEXTURE_ROAD);

	pOut = this->Canvas(64, 64);
	for(int iY = 0; iY < 64; iY++)
	{
		for(int iX = 0; iX < 64; iX++)
		{
			const float fGrain = NoiseAt(iX, iY, 0, 2) * 10.0f - ((iY & 31) < 1 ? 60.0f : 0.0f);
			*pOut++ = (iY < 32) ? Color(204.0f + fGrain, 32.0f + fGrain, 30.0f + fGrain) : Color(228.0f + fGrain, 228.0f + fGrain, 224.0f + fGrain);
		}
	}
	this->Finish(TEXTURE_KERB);

	pOut = this->Canvas(64, 16);
	for(int iPixel = 0; iPixel < 64 * 16; iPixel++)
	{
		const bool bWhite = (((iPixel & 63) >> 2) + (iPixel >> 8)) & 1;
		*pOut++ = bWhite ? Color(236.0f, 236.0f, 236.0f) : Color(24.0f, 24.0f, 26.0f);
	}
	this->Finish(TEXTURE_CHECKERS);
}

//The rail along the road, concrete, and the inside of a tunnel.
void RacerArt::MakeWalls(void)
{
	uint *pOut = this->Canvas(128, 64);
	for(int iY = 0; iY < 64; iY++)
	{
		for(int iX = 0; iX < 128; iX++)
		{
			//Two ridges from the side, on posts.
			const float fRidge = 0.5f - 0.5f * GameMath::Cos((float)iY / 40.0f * 2.0f * TWO_PI);
			const bool bPost = (iX & 63) < 7;
			uint uColor = 0;
			if(iY < 40)
			{
				const float fValue = 120.0f + fRidge * 105.0f + NoiseAt(iX, iY, 0, 4) * 5.0f - ((iX & 63) == 8 ? 50.0f : 0.0f);
				uColor = Color(fValue, fValue * 1.01f, fValue * 1.04f);
			}
			else if(bPost)
			{
				uColor = Color(86.0f, 88.0f, 92.0f);
			}
			*pOut++ = uColor;
		}
	}
	this->Finish(TEXTURE_RAIL);

	pOut = this->Canvas(128, 128);
	for(int iY = 0; iY < 128; iY++)
	{
		for(int iX = 0; iX < 128; iX++)
		{
			const float fValue = 150.0f + Clouds((float)iX / 16.0f, (float)iY / 16.0f, 5, 8, 15) * 50.0f - ((iX & 63) == 0 || (iY & 63) == 0 ? 36.0f : 0.0f);
			*pOut++ = Color(fValue, fValue * 0.98f, fValue * 0.94f);
		}
	}
	this->Finish(TEXTURE_CONCRETE);

	//Across: from one side over the top to the other side.
	pOut = this->Canvas(256, 64);
	for(int iY = 0; iY < 64; iY++)
	{
		for(int iX = 0; iX < 256; iX++)
		{
			const int iSide = GameMath::Min(iX, 255 - iX);
			const float fNoise = Clouds((float)iX / 16.0f, (float)iY / 16.0f, 4, 16, 15) * 26.0f;
			float fValue = 98.0f + fNoise - (iY < 2 ? 40.0f : 0.0f);
			uint uColor = Color(fValue, fValue * 0.95f, fValue * 0.86f);
			if(iSide < 40)
			{
				fValue = 168.0f + fNoise * 0.5f - ((iX % 10) == 0 || (iY & 7) == 0 ? 36.0f : 0.0f);	//Tiles.
				uColor = (iSide > 22 && iSide < 30) ? Color(fValue, fValue * 0.62f, 40.0f) : Color(fValue, fValue, fValue * 0.95f);
			}
			if(iSide > 84 && iSide < 92 && iY > 12 && iY < 52)
			{
				uColor = Color(255.0f, 240.0f, 190.0f);		//A lamp.
			}
			*pOut++ = uColor;
		}
	}
	this->Finish(TEXTURE_TUNNEL);
}

//The boards along the road. There are four on one picture, and one with arrows for the curves.
void RacerArt::MakeSigns(void)
{
	static const struct {
		const char *sText;
		uint uBack;
		uint uText;
	} gSigns[4] = {
		{ "TediOS", RGB(0, 84, 153), RGB(255, 255, 255) },
		{ "NTDLS", RGB(196, 30, 36), RGB(255, 240, 210) },
		{ "SFS DISKS", RGB(24, 26, 30), RGB(90, 220, 130) },
		{ "640 KB OIL", RGB(236, 190, 40), RGB(30, 30, 34) }
	};
	uint *pOut = this->Canvas(256, 256);
	Painter Paint(pOut, 256, 256);
	for(int iSign = 0; iSign < 4; iSign++)
	{
		const int iTop = iSign * 64;
		const int iScale = (strlen(gSigns[iSign].sText) > 6) ? 3 : 4;
		Paint.FillRect(0, iTop, 256, 64, gSigns[iSign].uBack);
		Paint.FillRect(0, iTop, 256, 3, gSigns[iSign].uText);
		Paint.FillRect(0, iTop + 61, 256, 3, gSigns[iSign].uText);
		Paint.DrawTextScaled((256 - Painter::TextWidth(gSigns[iSign].sText) * iScale) / 2, iTop + 32 - LINE_HEIGHT * iScale / 2, gSigns[iSign].sText,
			gSigns[iSign].uText, iScale);
	}
	for(int iPixel = 0; iPixel < 256 * 256; iPixel++)
	{
		pOut[iPixel] |= 0xFF000000ul;
	}
	this->Finish(TEXTURE_ADS);

	pOut = this->Canvas(64, 64);
	for(int iY = 0; iY < 64; iY++)
	{
		for(int iX = 0; iX < 64; iX++)
		{
			const int iPoint = (iX + GameMath::Abs(iY - 32)) & 63;
			*pOut++ = (iPoint > 28 && iPoint < 56) ? Color(250.0f, 250.0f, 250.0f) : Color(200.0f, 24.0f, 28.0f);
		}
	}
	this->Finish(TEXTURE_ARROWS);

	//People: heads and shirts in rows.
	pOut = this->Canvas(256, 128);
	for(int iPixel = 0; iPixel < 256 * 128; iPixel++)
	{
		pOut[iPixel] = Color(44.0f, 46.0f, 54.0f);
	}
	Painter Crowd(pOut, 256, 128);
	Random Chance(77);
	for(int iRow = 0; iRow < 8; iRow++)
	{
		for(int iSeat = 0; iSeat < 32; iSeat++)
		{
			if(Chance.Chance(12))
			{
				continue;
			}
			const int iX = iSeat * 8 + Chance.Range(0, 2);
			const int iY = iRow * 16 + Chance.Range(0, 2);
			static const uint gShirts[6] = { RGB(220, 60, 50), RGB(240, 240, 240), RGB(50, 110, 210), RGB(240, 200, 60), RGB(60, 160, 90), RGB(240, 130, 40) };
			static const uint gSkins[4] = { RGB(240, 200, 170), RGB(200, 150, 110), RGB(140, 95, 65), RGB(95, 62, 42) };
			Crowd.FillRect(iX, iY + 6, 6, 8, gShirts[Chance.Range(0, 5)] | 0xFF000000ul);
			Crowd.FillRect(iX + 1, iY + 1, 4, 5, gSkins[Chance.Range(0, 3)] | 0xFF000000ul);
		}
	}
	for(int iPixel = 0; iPixel < 256 * 128; iPixel++)
	{
		pOut[iPixel] |= 0xFF000000ul;
	}
	this->Finish(TEXTURE_CROWD);
}

//The fronts of two kinds of houses at night, some windows with light.
void RacerArt::MakeHouses(void)
{
	Random Chance(4711);
	for(int iKind = 0; iKind < 2; iKind++)
	{
		const int iColumns = iKind ? 8 : 16;
		const int iWidth = 128 / iColumns;
		uint *pOut = this->Canvas(128, 256);
		for(int iRow = 0; iRow < 16; iRow++)
		{
			const bool bFloorLit = Chance.Chance(iKind ? 30 : 8);
			for(int iColumn = 0; iColumn < iColumns; iColumn++)
			{
				const bool bLit = bFloorLit ? Chance.Chance(85) : Chance.Chance(24);
				const float fWarm = Chance.Float();
				const float fPower = 0.9f + Chance.Float() * 1.2f;
				for(int iY = 0; iY < 16; iY++)
				{
					for(int iX = 0; iX < iWidth; iX++)
					{
						const bool bWindow = iX > 0 && iX < iWidth - (iKind ? 1 : 3) && iY > 2 && iY < (iKind ? 15 : 12);
						const float fWall = (iKind ? 46.0f : 66.0f) + NoiseAt(iX, iY, 0, iRow * 100 + iColumn) * 6.0f;
						uint uColor = Color(fWall, fWall * 0.95f, fWall);
						if(bWindow)
						{
							const float fLight = fPower * (0.72f + 0.28f * NoiseAt(iX / 2, 0, 0, iRow * 64 + iColumn));
							uColor = bLit ? Color((170.0f + 60.0f * fWarm) * fLight, 168.0f * fLight, (170.0f - 90.0f * fWarm) * fLight) : Color(20.0f, 26.0f, 42.0f);
						}
						pOut[(iRow * 16 + iY) * 128 + iColumn * iWidth + iX] = uColor;
					}
				}
			}
		}
		this->Finish(iKind ? TEXTURE_OFFICE : TEXTURE_TOWER);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Trees. They are pictures that always turn to the camera. The middle of the lower edge is where they stand.

void RacerArt::MakePine(uint uLeaf, bool bSnow)
{
	uint *pOut = this->Canvas(128, 256);
	for(int iY = 0; iY < 256; iY++)
	{
		for(int iX = 0; iX < 128; iX++)
		{
			const float fX = ((float)iX - 63.5f) / 64.0f;
			const float fY = (float)iY / 256.0f;
			const float fDrop = GameMath::Max(fY * 9.0f - GameMath::Abs(fX) * 2.2f + 0.2f, 0.0f);	//The branches hang down.
			const float fLayer = fDrop - (float)(int)fDrop;			//Branches above each other, wider at their end.
			const float fRagged = NoiseAt(iX / 2, iY / 2, 0, 5) * 0.09f + Noise((float)iX / 5.0f, (float)iY / 5.0f, 0, 6) * 0.10f;
			const float fWidth = (fY - 0.03f) * (0.62f + fLayer * 0.36f) + fRagged * (0.3f + fY);
			if(fY > 0.03f && fY < 0.92f && GameMath::Abs(fX) < fWidth)
			{
				const float fLight = 0.62f + 0.35f * fX / GameMath::Max(fWidth, 0.05f) - fLayer * 0.34f + NoiseAt(iX / 2, iY / 2, 0, 8) * 0.18f + 0.25f;
				*pOut = (bSnow && fLayer < 0.35f) ? Scale(RGB(225, 232, 240), fLight + 0.3f) : Scale(uLeaf, fLight);
			}
			else if(fY >= 0.90f && GameMath::Abs(fX) < 0.07f)
			{
				*pOut = Scale(RGB(84, 62, 44), 0.8f + fX * 4.0f);
			}
			pOut++;
		}
	}
}

void RacerArt::MakeLeafTree(uint uLeaf, float fCrown)
{
	uint *pOut = this->Canvas(256, 256);
	//The crown is made of balls of leaves.
	Random Chance((uint)(fCrown * 100.0f) + uLeaf);
	float fBalls[14][3];
	for(int iBall = 0; iBall < 14; iBall++)
	{
		const float fAngle = Chance.Float() * TWO_PI;
		const float fOut = Chance.Float() * 0.5f;
		fBalls[iBall][0] = GameMath::Cos(fAngle) * fOut * 1.1f;
		fBalls[iBall][1] = fCrown + GameMath::Sin(fAngle) * fOut * 0.75f;
		fBalls[iBall][2] = 0.22f + Chance.Float() * 0.16f;
	}
	for(int iY = 0; iY < 256; iY++)
	{
		for(int iX = 0; iX < 256; iX++)
		{
			const float fX = ((float)iX - 127.5f) / 128.0f;
			const float fY = ((float)iY - 127.5f) / 128.0f;
			const float fLeaf = NoiseAt(iX / 2, iY / 2, 0, 5) * 0.05f + Noise((float)iX / 7.0f, (float)iY / 7.0f, 0, 6) * 0.07f;
			float fBest = -1.0f;
			for(int iBall = 0; iBall < 14; iBall++)
			{
				const float fFromX = fX - fBalls[iBall][0];
				const float fFromY = fY - fBalls[iBall][1];
				const float fInside = fBalls[iBall][2] + fLeaf - GameMath::Sqrt(fFromX * fFromX + fFromY * fFromY);
				if(fInside > 0.0f)
				{
					//The light comes from the upper right.
					const float fLight = 0.66f + (fFromX * 0.45f - fFromY * 0.85f) / fBalls[iBall][2] * 0.46f + NoiseAt(iX / 2, iY / 2, 0, 9) * 0.16f;
					fBest = GameMath::Max(fBest, fLight);
				}
			}
			if(fBest > -1.0f)
			{
				*pOut = Scale(uLeaf, fBest - fY * 0.15f);
			}
			else if(fY > fCrown && GameMath::Abs(fX) < 0.045f + (fY - 0.7f) * (fY > 0.7f ? 0.10f : 0.0f))
			{
				*pOut = Scale(RGB(92, 72, 54), 0.75f + fX * 6.0f);
			}
			pOut++;
		}
	}
}

void RacerArt::MakeCactus(void)
{
	//X, Y, the radius, and how far down each part goes.
	static const float gParts[5][4] = { { 0.5f, 0.10f, 0.085f, 1.0f }, { 0.20f, 0.34f, 0.06f, 0.60f }, { 0.80f, 0.24f, 0.06f, 0.50f }, { 0.35f, 0.60f, 0.06f, 0.60f }, { 0.65f, 0.50f, 0.06f, 0.50f } };
	uint *pOut = this->Canvas(128, 256);
	for(int iY = 0; iY < 256; iY++)
	{
		for(int iX = 0; iX < 128; iX++)
		{
			const float fX = ((float)iX + 0.5f) / 128.0f;
			const float fY = ((float)iY + 0.5f) / 256.0f;
			for(int iPart = 0; iPart < 5; iPart++)
			{
				const float *pPart = gParts[iPart];
				//The last two are the arms to the side.
				const bool bArm = iPart >= 3;
				const float fAcross = bArm ? (fY - pPart[1]) * 2.0f : fX - pPart[0];
				const bool bIn = bArm ? (GameMath::Abs(fX - pPart[0]) < 0.17f) : (fY > pPart[1] && fY < pPart[3]);
				const float fEnd = (!bArm && fY < pPart[1]) ? (pPart[1] - fY) * 2.0f : 0.0f;
				if((bIn || (!bArm && fEnd > 0.0f && fEnd * fEnd + fAcross * fAcross < pPart[2] * pPart[2])) && GameMath::Abs(fAcross) < pPart[2])
				{
					const float fSide = fAcross / pPart[2];
					const float fRib = ((int)((fSide + 1.0f) * 5.0f) & 1) ? 0.82f : 1.05f;
					*pOut = Scale(RGB(86, 124, 62), (0.80f + fSide * 0.35f) * fRib + NoiseAt(iX, iY, 0, 3) * 0.08f);
				}
			}
			pOut++;
		}
	}
}

void RacerArt::MakeRockPile(void)
{
	uint *pOut = this->Canvas(128, 128);
	for(int iY = 0; iY < 128; iY++)
	{
		for(int iX = 0; iX < 128; iX++)
		{
			const float fX = ((float)iX - 63.5f) / 64.0f;
			const float fY = (float)iY / 128.0f;
			const float fEdge = 0.25f + GameMath::Abs(Noise(fX * 2.5f, 0.5f, 0, 12)) * 0.4f + fX * fX * 0.75f;
			if(fY > fEdge && GameMath::Abs(fX) < 0.97f)
			{
				const float fCut = Noise(fX * 5.0f + fY * 3.0f, fY * 6.0f, 0, 17);
				*pOut = Scale(RGB(190, 112, 72), 0.72f + fCut * 0.3f + fX * 0.16f - (fY - fEdge) * 0.5f + Noise(fX * 30.0f, fY * 30.0f, 0, 4) * 0.1f);
			}
			pOut++;
		}
	}
}

void RacerArt::MakePalm(void)
{
	uint *pOut = this->Canvas(256, 256);
	for(int iY = 80; iY < 256; iY++)
	{
		const float fBend = (float)(256 - iY) * (float)(256 - iY) * 0.0007f;
		for(int iX = -5; iX <= 5; iX++)
		{
			pOut[iY * 256 + 110 + (int)fBend + iX] = Scale(RGB(126, 104, 78), 0.8f + (float)iX * 0.06f - ((iY % 9) < 2 ? 0.2f : 0.0f));
		}
	}
	//Leaves that bend down, with a fringe at both sides.
	for(int iLeaf = 0; iLeaf < 13; iLeaf++)
	{
		const float fAngle = -0.15f + (float)iLeaf / 12.0f * 3.44f;
		const float fAcross = GameMath::Cos(fAngle) * 1.25f;
		const float fUp = -GameMath::Sin(fAngle) * 0.95f;
		for(int iStep = 0; iStep < 200; iStep++)
		{
			const float fStep = (float)iStep / 200.0f;
			const float fX = 131.0f + fAcross * fStep * 84.0f;
			const float fY = 82.0f + fUp * fStep * 70.0f + fStep * fStep * 70.0f;
			const int iLength = (int)(15.0f * GameMath::Sin(fStep * 3.0f + 0.14f)) + 1;
			for(int iDown = -2; iDown < iLength; iDown++)
			{
				const int iPixelX = (int)(fX + fAcross * (float)iDown * 0.3f);
				const int iPixelY = (int)fY + iDown;
				if(iPixelX >= 2 && iPixelX < 254 && iPixelY >= 2 && iPixelY < 254 && ((iStep + iLeaf) % 4 < 3 || iDown < 2))
				{
					pOut[iPixelY * 256 + iPixelX] = Scale(RGB(72, 120, 52), 1.15f - (float)iDown * 0.045f + (float)(iLeaf & 1) * 0.12f);
				}
			}
		}
	}
}

void RacerArt::MakeTrees(int iTheme)
{
	for(int iKind = 0; iKind < TREE_KINDS; iKind++)
	{
		if(iTheme == THEME_CANYON)
		{
			switch(iKind)
			{
				case 0: this->MakeCactus(); break;
				case 1: this->MakeRockPile(); break;
				case 2: this->MakeLeafTree(RGB(132, 128, 66), 0.35f); break;
				default: this->MakeRockPile(); break;
			}
		}
		else{
			switch(iKind)
			{
				case 0: this->MakePine(RGB(44, 92, 50), false); break;
				case 1: this->MakeLeafTree(RGB(92, 140, 52), -0.25f); break;
				case 2: this->MakeLeafTree(RGB(150, 146, 54), -0.2f); break;
				default: this->MakePalm(); break;
			}
		}
		this->Finish(TEXTURE_TREE + iKind, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//fYaw and fPitch is where one looks.
uint RacerArt::SkyColor(const THEME *pTheme, float fYaw, float fPitch)
{
	const float fUp = GameMath::Sin(GameMath::Max(fPitch, 0.0f));
	uint uColor = Mix(pTheme->uSkyHorizon, pTheme->uSkyTop, 1.0f - (1.0f - fUp) * (1.0f - fUp) * (1.0f - fUp));
	//The sun, and the light around it.
	const float fSunUp = GameMath::Sin(pTheme->fSunPitch);
	const float fSunFlat = GameMath::Cos(pTheme->fSunPitch);
	const float fNear = fUp * fSunUp + GameMath::Cos(fPitch) * fSunFlat * GameMath::Cos(fYaw - pTheme->fSunYaw);
	if(fNear > 0.0f)
	{
		const float fWide = fNear * fNear * fNear * fNear;
		const float fClose = fWide * fWide * fWide * fWide * fWide * fWide;
		const uint uSun = Color(pTheme->Sun.fRed * 235.0f, pTheme->Sun.fGreen * 235.0f, pTheme->Sun.fBlue * 235.0f);
		uColor = Mix(uColor, uSun, (fWide * 0.22f + fClose * 0.6f) * (pTheme->bNight ? 0.5f : 1.0f));
		const float fDisk = pTheme->bNight ? 0.9997f : 0.99955f;
		uColor = (fNear > fDisk) ? Color(255.0f, 250.0f, 236.0f) : uColor;
	}
	return uColor;
}

void RacerArt::MakeSky(const THEME *pTheme, int iTheme)
{
	uint *pOut = this->Canvas(2048, 256);
	for(int iY = 0; iY < 256; iY++)
	{
		//More lines near the horizon, RacerScene uses the same formula.
		const float fPart = 1.0f - ((float)iY + 0.5f) / 256.0f;
		const float fPitch = SKY_LOW + fPart * fPart * (PI * 0.5f - SKY_LOW);
		const float fUp = GameMath::Max(GameMath::Sin(fPitch), 0.0f);
		for(int iX = 0; iX < 2048; iX++)
		{
			const float fAround = ((float)iX + 0.5f) / 2048.0f;
			const float fYaw = fAround * TWO_PI;
			uint uColor = SkyColor(pTheme, fYaw, fPitch);
			if(pTheme->bNight)
			{
				const uint uHash = ((uint)iX * 7919ul + (uint)iY * 104729ul) * 2654435769ul;
				if((uHash >> 21) == 5 && fUp > 0.08f)
				{
					uColor = Scale(uColor, 1.0f) + (((uHash >> 8) & 63) + 70) * 0x010101ul;
				}
			}

			//Clouds on a flat layer: the further away, the closer together. They start and end at the same place, around the sky.
			const float fFar = 1.0f / (fUp + 0.22f);
			const float fCloud = Clouds(fAround * 16.0f, fFar * 3.0f, 5, 16, 50 + iTheme) + Clouds(fAround * 32.0f, fFar * 7.0f, 4, 32, 60) * 0.4f;
			float fCover = Smooth(0.02f, 0.42f, fCloud) * Smooth(0.02f, 0.16f, fUp) * (pTheme->bNight ? 0.35f : 0.85f);
			const float fShade = 0.78f + GameMath::Clamp((0.5f - fCloud) * 0.5f, 0.0f, 0.3f);
			const uint uCloud = pTheme->bNight ? RGB(70, 66, 96) : Color(pTheme->Sun.fRed * 130.0f + 130.0f, pTheme->Sun.fGreen * 130.0f + 126.0f, pTheme->Sun.fBlue * 120.0f + 140.0f);
			uColor = Mix(uColor, Scale(uCloud, fShade), fCover);

			//Two rows of mountains, the further one paler.
			for(int iRow = 0; iRow < 2; iRow++)
			{
				const float fRidge = 0.052f - 0.018f * (float)iRow + Clouds(fAround * (float)(12 << iRow), 0.5f, 6, 12 << iRow, 80 + iRow) * (0.085f - 0.03f * (float)iRow);
				if(fPitch < fRidge)
				{
					const uint uMountain = (iTheme == THEME_CANYON) ? RGB(150, 84, 72) : (iTheme == THEME_CITY) ? RGB(22, 20, 36) : RGB(96, 122, 150);
					const float fDetail = 0.94f + Clouds(fAround * 96.0f, fPitch * 60.0f, 3, 96, 90) * 0.35f;
					uColor = Mix(Scale(uMountain, fDetail), pTheme->uFog, iRow ? 0.34f : 0.62f);
				}
			}
			uColor = Mix(uColor, pTheme->uFog, Smooth(0.02f, -0.03f, fPitch));
			*pOut++ = uColor | 0xFF000000ul;
		}
	}
	this->Finish(TEXTURE_SKY);

	//The same sky as seen on a car: the middle is straight up, the edge is the horizon.
	pOut = this->Canvas(256, 256);
	for(int iY = 0; iY < 256; iY++)
	{
		for(int iX = 0; iX < 256; iX++)
		{
			const float fX = ((float)iX - 127.5f) / 128.0f;
			const float fZ = ((float)iY - 127.5f) / 128.0f;
			const float fOut = GameMath::Min(GameMath::Sqrt(fX * fX + fZ * fZ), 1.0f);
			const float fYaw = GameMath::Atan2(fX, fZ);
			uint uColor = SkyColor(pTheme, fYaw, (1.0f - fOut) * PI * 0.5f);
			const float fCloud = Clouds(fX * 4.0f + 9.0f, fZ * 4.0f, 4, 0, 50);
			uColor = Mix(uColor, pTheme->bNight ? RGB(60, 58, 90) : RGB(255, 246, 236), Smooth(0.0f, 0.4f, fCloud) * 0.7f);
			//Dark things along the horizon, like trees and houses.
			const float fTop = 0.90f + Noise(fYaw * 6.0f, 0.5f, 0, 41) * 0.07f;
			uColor = Mix(uColor, Scale(pTheme->uFog, 0.25f), Smooth(fTop, fTop + 0.03f, fOut));
			if(pTheme->bNight && fOut > 0.35f && fOut < 0.8f && (int)(fYaw * 7.0f + 50.0f) % 3 == 0)
			{
				uColor = Mix(uColor, RGB(255, 214, 150), 0.55f);	//Lamps.
			}
			*pOut++ = uColor;
		}
	}
	this->Finish(TEXTURE_MIRROR, false);
}

//Lights, smoke, shadows, and the stripes of a balloon.
void RacerArt::MakeEffects(const THEME *pTheme)
{
	uint *pOut = this->Canvas(64, 64);
	for(int iPixel = 0; iPixel < 64 * 64; iPixel++)
	{
		const float fX = ((float)(iPixel & 63) - 31.5f) / 31.0f;
		const float fY = ((float)(iPixel >> 6) - 31.5f) / 31.0f;
		const float fPart = GameMath::Max(1.0f - GameMath::Sqrt(fX * fX + fY * fY), 0.0f);
		*pOut++ = 0x00FFFFFFul | ((uint)(fPart * fPart * (0.5f + 0.5f * fPart) * 255.0f) << 24);
	}
	this->Finish(TEXTURE_GLOW, false);

	pOut = this->Canvas(64, 64);
	for(int iPixel = 0; iPixel < 64 * 64; iPixel++)
	{
		const float fX = ((float)(iPixel & 63) - 31.5f) / 31.0f;
		const float fY = ((float)(iPixel >> 6) - 31.5f) / 31.0f;
		const float fNoise = Clouds((float)(iPixel & 63) / 12.0f, (float)(iPixel >> 6) / 12.0f, 4, 0, 3);
		const float fPart = Smooth(0.0f, 0.8f, 1.0f - GameMath::Sqrt(fX * fX + fY * fY) + fNoise * 0.45f) * Smooth(0.0f, 0.2f, 1.0f - GameMath::Sqrt(fX * fX + fY * fY));
		*pOut++ = Color(220.0f + fNoise * 60.0f, 220.0f + fNoise * 60.0f, 222.0f + fNoise * 60.0f, (int)(fPart * 220.0f));
	}
	this->Finish(TEXTURE_SMOKE, false);

	pOut = this->Canvas(64, 64);
	for(int iPixel = 0; iPixel < 64 * 64; iPixel++)
	{
		const float fX = GameMath::Max(GameMath::Abs((float)(iPixel & 63) - 31.5f) / 31.5f - 0.45f, 0.0f) / 0.55f;
		const float fY = GameMath::Max(GameMath::Abs((float)(iPixel >> 6) - 31.5f) / 31.5f - 0.65f, 0.0f) / 0.35f;
		*pOut++ = (uint)(Smooth(1.0f, 0.1f, GameMath::Sqrt(fX * fX + fY * fY)) * 200.0f) << 24;
	}
	this->Finish(TEXTURE_SHADOW, false);

	pOut = this->Canvas(32, 32);
	for(int iPixel = 0; iPixel < 32 * 32; iPixel++)
	{
		const float fX = GameMath::Abs((float)(iPixel & 31) - 15.5f) / 15.5f;
		*pOut++ = Color(16.0f, 16.0f, 18.0f, (int)(Smooth(1.0f, 0.6f, fX) * (150.0f + NoiseAt(iPixel & 31, iPixel >> 5, 0, 4) * 60.0f)));
	}
	this->Finish(TEXTURE_SKID);

	pOut = this->Canvas(64, 64);
	for(int iPixel = 0; iPixel < 64 * 64; iPixel++)
	{
		const bool bStripe = ((iPixel & 63) >> 3) & 1;
		const bool bBand = (iPixel >> 6) > 28 && (iPixel >> 6) < 36;
		*pOut++ = bBand ? Color(255.0f, 220.0f, 90.0f) : bStripe ? Color(230.0f, 60.0f, 50.0f) : Color(245.0f, 245.0f, 240.0f);
	}
	this->Finish(TEXTURE_BALLOON);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
