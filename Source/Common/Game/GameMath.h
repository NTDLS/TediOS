////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_GAMEMATH_H_
#define _GAME_GAMEMATH_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Math for games. Angles are in radians: PI is half a turn.
    The CPU has instructions for these, an application needs no library for them. They take about a hundred cycles, so
        keep the results of those that are needed for every pixel.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PI		3.14159265f
#define TWO_PI	6.28318531f

//For the small functions below. The applications are compiled without optimization, except for the files that ask for it, and
//	"inline" alone does nothing in the others.
#define GAME_INLINE		inline __attribute__((always_inline))

namespace GameMath {
	float Sin(float fAngle);
	float Cos(float fAngle);
	float Tan(float fAngle);
	float Atan2(float fY, float fX);	//The angle of the direction (fX, fY), -PI to PI.
	float Sqrt(float fValue);
	int Round(float fValue);			//To the nearest whole number.
	int Floor(float fValue);			//Down: -0.5 becomes -1, a cast makes it 0.

	GAME_INLINE float Abs(float fValue) { return (fValue < 0.0f) ? -fValue : fValue; }
	GAME_INLINE int Abs(int iValue) { return (iValue < 0) ? -iValue : iValue; }
	GAME_INLINE float Min(float fA, float fB) { return (fA < fB) ? fA : fB; }
	GAME_INLINE int Min(int iA, int iB) { return (iA < iB) ? iA : iB; }
	GAME_INLINE float Max(float fA, float fB) { return (fA > fB) ? fA : fB; }
	GAME_INLINE int Max(int iA, int iB) { return (iA > iB) ? iA : iB; }
	GAME_INLINE float Clamp(float fValue, float fMin, float fMax) { return (fValue < fMin) ? fMin : (fValue > fMax) ? fMax : fValue; }
	GAME_INLINE int Clamp(int iValue, int iMin, int iMax) { return (iValue < iMin) ? iMin : (iValue > iMax) ? iMax : iValue; }
	GAME_INLINE float Lerp(float fFrom, float fTo, float fPart) { return fFrom + (fTo - fFrom) * fPart; }	//fPart 0 is fFrom, 1 is fTo.
	float WrapAngle(float fAngle);		//The same direction, -PI to PI.

	//uColor with a brightness of uLight / 256, 256 being as it is.
	GAME_INLINE uint Shade(uint uColor, uint uLight)
	{
		return ((((uColor & 0x00FF00FF) * uLight) >> 8) & 0x00FF00FF) | ((((uColor & 0x0000FF00) * uLight) >> 8) & 0x0000FF00);
	}
	uint MixColors(uint uFrom, uint uTo, uint uPart);	//uPart 0 is uFrom, 256 is uTo.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A place or a direction on a flat map.

class Vector2 {
public:
	GAME_INLINE Vector2(void) { this->fX = this->fY = 0.0f; }
	GAME_INLINE Vector2(float fX, float fY) { this->fX = fX; this->fY = fY; }

	GAME_INLINE Vector2 operator+(const Vector2 &vOther) const { return Vector2(this->fX + vOther.fX, this->fY + vOther.fY); }
	GAME_INLINE Vector2 operator-(const Vector2 &vOther) const { return Vector2(this->fX - vOther.fX, this->fY - vOther.fY); }
	GAME_INLINE Vector2 operator*(float fScale) const { return Vector2(this->fX * fScale, this->fY * fScale); }
	GAME_INLINE float Dot(const Vector2 &vOther) const { return this->fX * vOther.fX + this->fY * vOther.fY; }
	GAME_INLINE float Length(void) const { return GameMath::Sqrt(this->Dot(*this)); }
	Vector2 Normalized(void) const;				//With a length of 1. (0, 0) stays what it is.
	Vector2 Rotated(float fAngle) const;
	GAME_INLINE float Angle(void) const { return GameMath::Atan2(this->fY, this->fX); }
	static Vector2 FromAngle(float fAngle) { return Vector2(GameMath::Cos(fAngle), GameMath::Sin(fAngle)); }

	float fX;
	float fY;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Random numbers. The same seed gives the same numbers, like for a game with a number that can be played again.

class Random {
public:
	Random(void);								//Other numbers every time.
	Random(uint uSeed) { this->SetSeed(uSeed); }

	void SetSeed(uint uSeed);
	uint Next(void);							//Any 32 bits.
	int Range(int iMin, int iMax);				//Including both.
	float Float(void);							//From 0 up to 1, never 1 itself.
	bool Chance(int iPercent) { return this->Range(0, 99) < iPercent; }
	void Shuffle(int *pItems, int iCount);

private:
	uint uState;								//Never 0.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
