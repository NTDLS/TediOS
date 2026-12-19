////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_GAMEMATH_CPP_
#define _GAME_GAMEMATH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of GameMath.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2") //Games call these many times for every frame.

#include "GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

float GameMath::Sin(float fAngle)
{
	float fResult;
	__asm__ ("fsin" : "=t"(fResult) : "0"(fAngle));
	return fResult;
}

float GameMath::Cos(float fAngle)
{
	float fResult;
	__asm__ ("fcos" : "=t"(fResult) : "0"(fAngle));
	return fResult;
}

float GameMath::Tan(float fAngle)
{
	return Sin(fAngle) / Cos(fAngle);
}

float GameMath::Atan2(float fY, float fX)
{
	float fResult;
	__asm__ ("fpatan" : "=t"(fResult) : "0"(fX), "u"(fY) : "st(1)");
	return fResult;
}

float GameMath::Sqrt(float fValue)
{
	float fResult;
	__asm__ ("fsqrt" : "=t"(fResult) : "0"(fValue));
	return fResult;
}

//One instruction, a lot faster than a cast: that has to change how the CPU rounds, and change it back.
int GameMath::Round(float fValue)
{
	int iResult;
	__asm__ ("fistpl %0" : "=m"(iResult) : "t"(fValue) : "st");
	return iResult;
}

int GameMath::Floor(float fValue)
{
	const int iResult = (int)fValue;
	return ((float)iResult > fValue) ? iResult - 1 : iResult;
}

//Takes off whole turns, so that two angles can be compared: 350 degrees becomes -10.
float GameMath::WrapAngle(float fAngle)
{
	return fAngle - TWO_PI * (float)Round(fAngle / TWO_PI);
}

//A color between two others, like for a fade.
uint GameMath::MixColors(uint uFrom, uint uTo, uint uPart)
{
	return Shade(uFrom, 256 - uPart) + Shade(uTo, uPart);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The same direction with a length of 1, like for a speed that is the same in all directions.
Vector2 Vector2::Normalized(void) const
{
	const float fLength = this->Length();
	return (fLength > 0.0f) ? *this * (1.0f / fLength) : *this;
}

//Turned around (0, 0), from X towards Y: to the right on a screen, where Y is down.
Vector2 Vector2::Rotated(float fAngle) const
{
	const float fCos = GameMath::Cos(fAngle);
	const float fSin = GameMath::Sin(fAngle);
	return Vector2(this->fX * fCos - this->fY * fSin, this->fX * fSin + this->fY * fCos);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Random::Random(void)
{
	uint uClock;
	uint uHigh;
	__asm__ __volatile__ ("rdtsc" : "=a"(uClock), "=d"(uHigh)); //Two programs that start at the same time differ too.
	this->SetSeed(uClock ^ (uHigh << 16) ^ (GetTickCount() * 2654435769ul));
}

void Random::SetSeed(uint uSeed)
{
	//Seeds next to each other, like 1 and 2, have to give very different numbers.
	uSeed = (uSeed ^ (uSeed >> 16)) * 0x45D9F3Bul;
	uSeed = (uSeed ^ (uSeed >> 16)) * 0x45D9F3Bul;
	uSeed ^= uSeed >> 16;
	this->uState = uSeed ? uSeed : 2463534242ul;
}

uint Random::Next(void)
{
	//Xorshift, by Marsaglia.
	this->uState ^= this->uState << 13;
	this->uState ^= this->uState >> 17;
	this->uState ^= this->uState << 5;
	return this->uState;
}

int Random::Range(int iMin, int iMax)
{
	return (iMax > iMin) ? iMin + (int)((this->Next() >> 1) % (uint)(iMax - iMin + 1)) : iMin;
}

float Random::Float(void)
{
	return (float)(int)(this->Next() >> 8) / 16777216.0f;
}

//Puts the items in a random order, where every order is as likely as any other (Fisher-Yates).
void Random::Shuffle(int *pItems, int iCount)
{
	for(int iItem = iCount - 1; iItem > 0; iItem--)
	{
		const int iOther = this->Range(0, iItem);
		const int iSwap = pItems[iItem];
		pItems[iItem] = pItems[iOther];
		pItems[iOther] = iSwap;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
