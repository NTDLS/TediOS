////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME3D_OBJREADER_CPP_
#define _GAME3D_OBJREADER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    True
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "ObjReader.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHARP_EDGE			0.5f	//The cosine of 60 degrees.
#define MAX_DIGITS			9		//Of a number. More do not fit in an int, and a float does not have them either.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ObjReader::ObjReader(void)
{
	this->pPositions = NULL;
	this->iPositions = this->iMaxPositions = 0;
	this->pPlaces = NULL;
	this->iPlaces = this->iMaxPlaces = 0;
	this->pNormals = NULL;
	this->iNormals = this->iMaxNormals = 0;
	this->pCorners = NULL;
	this->iCorners = this->iMaxCorners = 0;
	this->pFirstCorner = NULL;
	this->pText = this->pEnd = NULL;
	this->sError = "";
}

ObjReader::~ObjReader(void)
{
	free(this->pPositions);
	free(this->pPlaces);
	free(this->pNormals);
	free(this->pCorners);
	free(this->pFirstCorner);
}

//Room for one more, twice as many when it is full. False if there is no memory.
template <typename TYPE> bool ObjReader::MakeRoom(TYPE **pItems, int iCount, int *pMax)
{
	if(iCount < *pMax)
	{
		return true;
	}
	const int iMax = *pMax ? *pMax * 2 : 1024;
	TYPE *pNew = (TYPE *)malloc(iMax * sizeof(TYPE));
	if(!pNew)
	{
		return false;
	}
	if(*pItems)
	{
		memcpy(pNew, *pItems, iCount * sizeof(TYPE));
		free(*pItems);
	}
	*pItems = pNew;
	*pMax = iMax;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The text. Nothing reads past pEnd: there does not have to be a zero.

//A backslash at the end of a line means that it goes on in the next one.
void ObjReader::SkipSpaces(void)
{
	while(this->pText < this->pEnd)
	{
		if(*this->pText == ' ' || *this->pText == '\t' || *this->pText == '\r')
		{
			this->pText++;
		}
		else if(*this->pText == '\\')
		{
			this->SkipLine();
		}
		else{
			return;
		}
	}
}

//To the start of the next line.
void ObjReader::SkipLine(void)
{
	while(this->pText < this->pEnd && *this->pText != '\n')
	{
		this->pText++;
	}
	if(this->pText < this->pEnd)
	{
		this->pText++;
	}
}

//Does the line start with this word? Goes past it then.
bool ObjReader::IsWord(const char *sWord)
{
	const char *pAt = this->pText;
	while(*sWord && pAt < this->pEnd && *pAt == *sWord)
	{
		pAt++;
		sWord++;
	}
	if(*sWord || pAt >= this->pEnd || (*pAt != ' ' && *pAt != '\t'))
	{
		return false;
	}
	this->pText = pAt;
	return true;
}

//Like "-1.25" or "3.2e-05". 0 if there is none.
float ObjReader::ReadNumber(void)
{
	this->SkipSpaces();
	const bool bMinus = this->pText < this->pEnd && *this->pText == '-';
	if(this->pText < this->pEnd && (*this->pText == '-' || *this->pText == '+'))
	{
		this->pText++;
	}
	int iDigits = 0;	//All digits as a whole number, and where the point belongs in it.
	int iPower = 0;
	int iCount = 0;
	bool bPoint = false;
	for(; this->pText < this->pEnd; this->pText++)
	{
		const char cAt = *this->pText;
		if(cAt == '.' && !bPoint)
		{
			bPoint = true;
		}
		else if(cAt >= '0' && cAt <= '9')
		{
			if(iCount < MAX_DIGITS)
			{
				iDigits = iDigits * 10 + cAt - '0';
				iCount += iDigits ? 1 : 0;
				iPower -= bPoint ? 1 : 0;
			}
			else{
				iPower += bPoint ? 0 : 1;
			}
		}
		else{
			break;
		}
	}
	if(this->pText < this->pEnd && (*this->pText == 'e' || *this->pText == 'E'))
	{
		this->pText++;
		const bool bSmall = this->pText < this->pEnd && *this->pText == '-';
		if(this->pText < this->pEnd && (*this->pText == '-' || *this->pText == '+'))
		{
			this->pText++;
		}
		int iExponent = 0;
		for(; this->pText < this->pEnd && *this->pText >= '0' && *this->pText <= '9'; this->pText++)
		{
			iExponent = GameMath::Min(iExponent * 10 + *this->pText - '0', 1000);
		}
		iPower += bSmall ? -iExponent : iExponent;
	}

	float fValue = (float)iDigits;
	for(iPower = GameMath::Clamp(iPower, -60, 30); iPower < 0; iPower++)
	{
		fValue /= 10.0f;
	}
	for(; iPower > 0; iPower--)
	{
		fValue *= 10.0f;
	}
	return bMinus ? -fValue : fValue;
}

//The index of a corner, as one from 0. -1 if there is no number here. False if it is not one of the iCount that there are.
bool ObjReader::ReadIndex(int iCount, int *pOut)
{
	*pOut = -1;
	const bool bBack = this->pText < this->pEnd && *this->pText == '-';
	const char *pDigits = this->pText + (bBack ? 1 : 0);
	int iValue = 0;
	const char *pAt = pDigits;
	for(; pAt < this->pEnd && *pAt >= '0' && *pAt <= '9'; pAt++)
	{
		iValue = GameMath::Min(iValue, 99999999) * 10 + *pAt - '0';
	}
	if(pAt == pDigits)
	{
		return !bBack;
	}
	this->pText = pAt;
	*pOut = bBack ? iCount - iValue : iValue - 1;
	return *pOut >= 0 && *pOut < iCount;
}

//The numbers of a "v", "vt" or "vn" line.
bool ObjReader::ReadVector(Vector3 **pItems, int *pCount, int *pMax)
{
	if(!MakeRoom(pItems, *pCount, pMax))
	{
		this->sError = "Not enough memory";
		return false;
	}
	Vector3 *pItem = &(*pItems)[(*pCount)++];
	pItem->fX = this->ReadNumber();
	pItem->fY = this->ReadNumber();
	pItem->fZ = this->ReadNumber();
	return true;
}

//The corners of an "f" line. The triangles all start at the first one, which is right for every face without a dent.
bool ObjReader::ReadFace(void)
{
	CORNER First;
	CORNER Last;
	memset(&First, 0, sizeof(First));
	memset(&Last, 0, sizeof(Last));
	for(int iCorner = 0;; iCorner++)
	{
		this->SkipSpaces();
		if(this->pText >= this->pEnd || *this->pText == '\n' || *this->pText == '#')
		{
			return true;
		}
		CORNER New;
		New.iTexture = New.iNormal = New.iNext = -1;
		bool bGood = this->ReadIndex(this->iPositions, &New.iPosition) && New.iPosition >= 0;
		if(bGood && this->pText < this->pEnd && *this->pText == '/')
		{
			this->pText++;
			bGood = this->ReadIndex(this->iPlaces, &New.iTexture);
			if(bGood && this->pText < this->pEnd && *this->pText == '/')
			{
				this->pText++;
				bGood = this->ReadIndex(this->iNormals, &New.iNormal);
			}
		}
		if(!bGood)
		{
			this->sError = "A face has a corner that does not exist";
			return false;
		}
		if(iCorner >= 2)
		{
			const CORNER *pThree[3] = { &First, &Last, &New };
			for(int iPart = 0; iPart < 3; iPart++)
			{
				if(!MakeRoom(&this->pCorners, this->iCorners, &this->iMaxCorners))
				{
					this->sError = "Not enough memory";
					return false;
				}
				this->pCorners[this->iCorners++] = *pThree[iPart];
			}
		}
		if(iCorner == 0)
		{
			First = New;
		}
		Last = New;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The mesh.

//Of the triangle with this corner. Not normalized: a large triangle counts more when they are added.
Vector3 ObjReader::FaceNormal(int iCorner) const
{
	const CORNER *pTriangle = &this->pCorners[iCorner - iCorner % 3];
	const Vector3 vA = this->pPositions[pTriangle[0].iPosition];
	return (this->pPositions[pTriangle[1].iPosition] - vA).Cross(this->pPositions[pTriangle[2].iPosition] - vA);
}

//For a corner without a normal: the one of its triangle, mixed with those around it that face nearly the same way.
Vector3 ObjReader::MakeNormal(int iCorner) const
{
	const Vector3 vOwn = this->FaceNormal(iCorner).Normalized();
	Vector3 vSum;
	for(int iOther = this->pFirstCorner[this->pCorners[iCorner].iPosition]; iOther >= 0; iOther = this->pCorners[iOther].iNext)
	{
		const Vector3 vOther = this->FaceNormal(iOther);
		if(vOther.Normalized().Dot(vOwn) > SHARP_EDGE)
		{
			vSum = vSum + vOther;
		}
	}
	return vSum.Normalized();
}

//A vertex for each corner, but only one for those with the same position, texture and normal.
bool ObjReader::MakeMesh(Mesh *pMesh)
{
	this->pFirstCorner = (int *)malloc(this->iPositions * sizeof(int));
	int *pFirstMade = (int *)malloc(this->iPositions * sizeof(int));
	MADE *pMade = (MADE *)malloc(this->iCorners * sizeof(MADE));
	const bool bMemory = this->pFirstCorner && pFirstMade && pMade;
	if(bMemory)
	{
		for(int iPosition = 0; iPosition < this->iPositions; iPosition++)
		{
			this->pFirstCorner[iPosition] = -1;
			pFirstMade[iPosition] = -1;
		}
		for(int iCorner = 0; iCorner < this->iCorners; iCorner++)
		{
			CORNER *pCorner = &this->pCorners[iCorner];
			pCorner->iNext = this->pFirstCorner[pCorner->iPosition];
			this->pFirstCorner[pCorner->iPosition] = iCorner;
		}
	}

	int iThree[3];
	for(int iCorner = 0; bMemory && iCorner < this->iCorners; iCorner++)
	{
		const CORNER *pCorner = &this->pCorners[iCorner];
		Vector3 vNormal = (pCorner->iNormal >= 0) ? this->pNormals[pCorner->iNormal].Normalized() : this->MakeNormal(iCorner);
		vNormal.fZ = -vNormal.fZ;

		int iVertex = pFirstMade[pCorner->iPosition];
		while(iVertex >= 0 && (pMade[iVertex].iTexture != pCorner->iTexture || pMesh->Vertices()[iVertex].vNormal.Dot(vNormal) < 0.9999f))
		{
			iVertex = pMade[iVertex].iNext;
		}
		if(iVertex < 0)
		{
			Vector3 vAt = this->pPositions[pCorner->iPosition];
			vAt.fZ = -vAt.fZ;
			//The first line of a texture is at its top here, and at its bottom in the file.
			const Vector3 vPlace = (pCorner->iTexture >= 0) ? this->pPlaces[pCorner->iTexture] : Vector3(0.0f, 1.0f, 0.0f);
			iVertex = pMesh->AddVertex(vAt, vNormal, vPlace.fX, 1.0f - vPlace.fY);
			pMade[iVertex].iTexture = pCorner->iTexture;
			pMade[iVertex].iNext = pFirstMade[pCorner->iPosition];
			pFirstMade[pCorner->iPosition] = iVertex;
		}
		iThree[iCorner % 3] = iVertex;
		if(iCorner % 3 == 2)
		{
			pMesh->AddTriangle(iThree[0], iThree[1], iThree[2]);
		}
	}
	free(pFirstMade);
	free(pMade);
	return bMemory;
}

const char *ObjReader::Read(const char *sText, uint uSize, Mesh *pMesh)
{
	this->pText = sText;
	this->pEnd = sText + uSize;
	this->sError = "";
	this->iPositions = this->iPlaces = this->iNormals = this->iCorners = 0;

	bool bGood = true;
	while(bGood && this->pText < this->pEnd)
	{
		this->SkipSpaces();
		if(this->IsWord("v"))
		{
			bGood = this->ReadVector(&this->pPositions, &this->iPositions, &this->iMaxPositions);
		}
		else if(this->IsWord("vt"))
		{
			bGood = this->ReadVector(&this->pPlaces, &this->iPlaces, &this->iMaxPlaces);
		}
		else if(this->IsWord("vn"))
		{
			bGood = this->ReadVector(&this->pNormals, &this->iNormals, &this->iMaxNormals);
		}
		else if(this->IsWord("f"))
		{
			bGood = this->ReadFace();
		}
		this->SkipLine();
	}
	if(!bGood)
	{
		return this->sError;
	}
	if(!this->iCorners)
	{
		return "There are no faces in it, so it is not an OBJ file";
	}
	return this->MakeMesh(pMesh) ? "" : "Not enough memory";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
