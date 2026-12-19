////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME3D_MATH3D_H_
#define _GAME3D_MATH3D_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Vector3: a place or a direction. Matrix3D: how an object is turned, scaled and moved. They are put together from
        right to left, like "first turn it, then move it":

            Matrix3D mWorld = Matrix3D::Translate(0.0f, 1.0f, 5.0f) * Matrix3D::RotateY(fAngle);
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Game/GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Vector3 {
public:
	GAME_INLINE Vector3(void) { this->fX = this->fY = this->fZ = 0.0f; }
	GAME_INLINE Vector3(float fX, float fY, float fZ) { this->fX = fX; this->fY = fY; this->fZ = fZ; }

	GAME_INLINE Vector3 operator+(const Vector3 &vOther) const { return Vector3(this->fX + vOther.fX, this->fY + vOther.fY, this->fZ + vOther.fZ); }
	GAME_INLINE Vector3 operator-(const Vector3 &vOther) const { return Vector3(this->fX - vOther.fX, this->fY - vOther.fY, this->fZ - vOther.fZ); }
	GAME_INLINE Vector3 operator*(float fScale) const { return Vector3(this->fX * fScale, this->fY * fScale, this->fZ * fScale); }
	GAME_INLINE float Dot(const Vector3 &vOther) const { return this->fX * vOther.fX + this->fY * vOther.fY + this->fZ * vOther.fZ; }
	Vector3 Cross(const Vector3 &vOther) const;		//At a right angle to both.
	GAME_INLINE float Length(void) const { return GameMath::Sqrt(this->Dot(*this)); }
	Vector3 Normalized(void) const;					//With a length of 1. (0, 0, 0) stays what it is.

	float fX;
	float fY;
	float fZ;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Matrix3D {
public:
	Matrix3D(void);									//Changes nothing.

	static Matrix3D Translate(float fX, float fY, float fZ);
	static Matrix3D Translate(const Vector3 &vBy) { return Translate(vBy.fX, vBy.fY, vBy.fZ); }
	static Matrix3D Scale(float fScale);
	static Matrix3D RotateX(float fAngle);			//The top towards +Z.
	static Matrix3D RotateY(float fAngle);			//To the right, seen from above.
	static Matrix3D RotateZ(float fAngle);			//To the left, seen from a camera that has not been turned.

	Matrix3D operator*(const Matrix3D &mFirst) const;	//mFirst, and then this one.
	Vector3 Point(const Vector3 &vPoint) const;		//Where a point goes.
	Vector3 Direction(const Vector3 &vDirection) const;	//Turned and scaled, but not moved.

	float fCells[3][4];								//The rows of X, Y and Z. The last column is added.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
