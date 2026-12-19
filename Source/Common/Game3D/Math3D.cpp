////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME3D_MATH3D_CPP_
#define _GAME3D_MATH3D_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Math3D.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2") //Games call these many times for every frame.

#include "../STDLib.H"
#include "Math3D.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For two edges of a triangle, this is the direction that the triangle faces.
Vector3 Vector3::Cross(const Vector3 &vOther) const
{
	return Vector3(this->fY * vOther.fZ - this->fZ * vOther.fY, this->fZ * vOther.fX - this->fX * vOther.fZ,
		this->fX * vOther.fY - this->fY * vOther.fX);
}

Vector3 Vector3::Normalized(void) const
{
	const float fLength = this->Length();
	return (fLength > 0.0f) ? *this * (1.0f / fLength) : *this;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Matrix3D::Matrix3D(void)
{
	memset(this->fCells, 0, sizeof(this->fCells));
	this->fCells[0][0] = 1.0f;
	this->fCells[1][1] = 1.0f;
	this->fCells[2][2] = 1.0f;
}

Matrix3D Matrix3D::Translate(float fX, float fY, float fZ)
{
	Matrix3D mResult;
	mResult.fCells[0][3] = fX;
	mResult.fCells[1][3] = fY;
	mResult.fCells[2][3] = fZ;
	return mResult;
}

Matrix3D Matrix3D::Scale(float fScale)
{
	Matrix3D mResult;
	mResult.fCells[0][0] = fScale;
	mResult.fCells[1][1] = fScale;
	mResult.fCells[2][2] = fScale;
	return mResult;
}

//Turns iTo towards iFrom.
static Matrix3D Rotate(float fAngle, int iFrom, int iTo)
{
	Matrix3D mResult;
	const float fCos = GameMath::Cos(fAngle);
	const float fSin = GameMath::Sin(fAngle);
	mResult.fCells[iFrom][iFrom] = fCos;
	mResult.fCells[iFrom][iTo] = fSin;
	mResult.fCells[iTo][iFrom] = -fSin;
	mResult.fCells[iTo][iTo] = fCos;
	return mResult;
}

Matrix3D Matrix3D::RotateX(float fAngle)
{
	return Rotate(fAngle, 2, 1);
}

Matrix3D Matrix3D::RotateY(float fAngle)
{
	return Rotate(fAngle, 0, 2);
}

Matrix3D Matrix3D::RotateZ(float fAngle)
{
	return Rotate(fAngle, 1, 0);
}

//One matrix that does what both do, so that each vertex is only multiplied once.
Matrix3D Matrix3D::operator*(const Matrix3D &mFirst) const
{
	Matrix3D mResult;
	for(int iRow = 0; iRow < 3; iRow++)
	{
		for(int iColumn = 0; iColumn < 4; iColumn++)
		{
			float fSum = (iColumn == 3) ? this->fCells[iRow][3] : 0.0f;
			for(int iCell = 0; iCell < 3; iCell++)
			{
				fSum += this->fCells[iRow][iCell] * mFirst.fCells[iCell][iColumn];
			}
			mResult.fCells[iRow][iColumn] = fSum;
		}
	}
	return mResult;
}

Vector3 Matrix3D::Direction(const Vector3 &vDirection) const
{
	return Vector3(
		this->fCells[0][0] * vDirection.fX + this->fCells[0][1] * vDirection.fY + this->fCells[0][2] * vDirection.fZ,
		this->fCells[1][0] * vDirection.fX + this->fCells[1][1] * vDirection.fY + this->fCells[1][2] * vDirection.fZ,
		this->fCells[2][0] * vDirection.fX + this->fCells[2][1] * vDirection.fY + this->fCells[2][2] * vDirection.fZ);
}

Vector3 Matrix3D::Point(const Vector3 &vPoint) const
{
	return this->Direction(vPoint) + Vector3(this->fCells[0][3], this->fCells[1][3], this->fCells[2][3]);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
