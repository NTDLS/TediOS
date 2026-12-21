////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME3D_MESH_CPP_
#define _GAME3D_MESH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Mesh.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Mesh.h"
#include "ObjReader.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Mesh::Mesh(void)
{
	this->pVertices = NULL;
	this->iVertices = 0;
	this->iMaxVertices = 0;
	this->pTriangles = NULL;
	this->iTriangles = 0;
	this->iMaxTriangles = 0;
	this->sError = "";
}

Mesh::~Mesh(void)
{
	delete [] this->pVertices;
	delete [] this->pTriangles;
}

void Mesh::Clear(void)
{
	this->iVertices = 0;
	this->iTriangles = 0;
}

//Makes room for twice as many when they are full, so that a large mesh is not copied for every vertex.
int Mesh::AddVertex(const Vector3 &vPosition, const Vector3 &vNormal, float fU, float fV)
{
	if(this->iVertices == this->iMaxVertices)
	{
		this->iMaxVertices = this->iMaxVertices ? this->iMaxVertices * 2 : 64;
		VERTEX3D *pNew = new VERTEX3D[this->iMaxVertices];
		if(this->pVertices)
		{
			memcpy(pNew, this->pVertices, this->iVertices * sizeof(VERTEX3D));
		}
		delete [] this->pVertices;
		this->pVertices = pNew;
	}
	VERTEX3D *pVertex = &this->pVertices[this->iVertices];
	pVertex->vPosition = vPosition;
	pVertex->vNormal = vNormal;
	pVertex->fU = fU;
	pVertex->fV = fV;
	return this->iVertices++;
}

//The renderer leaves out triangles that are counterclockwise on the screen, because those face away. So this puts the corners in
//	the order that is clockwise from the side of the normals.
void Mesh::AddTriangle(int iA, int iB, int iC)
{
	const Vector3 vA = this->pVertices[iA].vPosition;
	const Vector3 vB = this->pVertices[iB].vPosition - vA;
	const Vector3 vC = this->pVertices[iC].vPosition - vA;
	const Vector3 vFace = vB.Cross(vC);
	if(vFace.Dot(vFace) <= 1.0e-10f * vB.Dot(vB) * vC.Dot(vC))
	{
		return; //A line, like at the poles of a sphere. Compared to its sides, because a model can be of any size.
	}
	if(this->iTriangles == this->iMaxTriangles)
	{
		this->iMaxTriangles = this->iMaxTriangles ? this->iMaxTriangles * 2 : 64;
		int *pNew = new int[this->iMaxTriangles * 3];
		if(this->pTriangles)
		{
			memcpy(pNew, this->pTriangles, this->iTriangles * 3 * sizeof(int));
		}
		delete [] this->pTriangles;
		this->pTriangles = pNew;
	}

	//Clockwise, seen from the outside.
	const Vector3 vOutside = this->pVertices[iA].vNormal + this->pVertices[iB].vNormal + this->pVertices[iC].vNormal;
	const bool bClockwise = vFace.Dot(vOutside) >= 0.0f;
	int *pTriangle = &this->pTriangles[this->iTriangles * 3];
	pTriangle[0] = iA;
	pTriangle[1] = bClockwise ? iB : iC;
	pTriangle[2] = bClockwise ? iC : iB;
	this->iTriangles++;
}

void Mesh::AddQuad(int iA, int iB, int iC, int iD)
{
	this->AddTriangle(iA, iB, iC);
	this->AddTriangle(iA, iC, iD);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Each side has its own four vertices, with a normal that is at a right angle to it: else the edges would look round.
void Mesh::CreateBox(float fWidth, float fHeight, float fDepth)
{
	this->Clear();
	const Vector3 vHalf(fWidth / 2.0f, fHeight / 2.0f, fDepth / 2.0f);
	for(int iSide = 0; iSide < 6; iSide++)
	{
		//The direction it faces, and the ones to the right and up on it.
		const float fSign = (iSide & 1) ? 1.0f : -1.0f;
		Vector3 vNormal, vRight, vUp(0.0f, 1.0f, 0.0f);
		if(iSide < 2)
		{
			vNormal = Vector3(0.0f, 0.0f, fSign);
			vRight = Vector3(-fSign, 0.0f, 0.0f);
		}
		else if(iSide < 4)
		{
			vNormal = Vector3(fSign, 0.0f, 0.0f);
			vRight = Vector3(0.0f, 0.0f, fSign);
		}
		else{
			vNormal = Vector3(0.0f, fSign, 0.0f);
			vRight = Vector3(1.0f, 0.0f, 0.0f);
			vUp = Vector3(0.0f, 0.0f, fSign);
		}
		const int iFirst = this->iVertices;
		for(int iCorner = 0; iCorner < 4; iCorner++)
		{
			const float fRight = (iCorner == 1 || iCorner == 2) ? 1.0f : -1.0f;
			const float fUp = (iCorner < 2) ? 1.0f : -1.0f;
			const Vector3 vAt = vNormal + vRight * fRight + vUp * fUp;
			this->AddVertex(Vector3(vAt.fX * vHalf.fX, vAt.fY * vHalf.fY, vAt.fZ * vHalf.fZ), vNormal,
				(fRight + 1.0f) / 2.0f, (1.0f - fUp) / 2.0f);
		}
		this->AddQuad(iFirst, iFirst + 1, iFirst + 2, iFirst + 3);
	}
}

//Rows from the top to the bottom. The first and last vertex of a row are at the same place, with the left and the right edge
//	of the texture.
void Mesh::CreateSphere(float fRadius, int iSides)
{
	this->Clear();
	const int iRows = iSides / 2;
	for(int iRow = 0; iRow <= iRows; iRow++)
	{
		const float fDown = PI * (float)iRow / (float)iRows;
		for(int iSide = 0; iSide <= iSides; iSide++)
		{
			const float fAround = TWO_PI * (float)iSide / (float)iSides;
			const Vector3 vNormal(GameMath::Sin(fDown) * GameMath::Cos(fAround), GameMath::Cos(fDown),
				GameMath::Sin(fDown) * GameMath::Sin(fAround));
			this->AddVertex(vNormal * fRadius, vNormal, 2.0f * (float)iSide / (float)iSides, (float)iRow / (float)iRows);
		}
	}
	for(int iRow = 0; iRow < iRows; iRow++)
	{
		for(int iSide = 0; iSide < iSides; iSide++)
		{
			const int iFirst = iRow * (iSides + 1) + iSide;
			this->AddQuad(iFirst, iFirst + 1, iFirst + iSides + 2, iFirst + iSides + 1);
		}
	}
}

//A circle of circles: iSides around the hole, iThicknessSides around the tube.
void Mesh::CreateRing(float fRadius, float fThickness, int iSides, int iThicknessSides)
{
	this->Clear();
	for(int iSide = 0; iSide <= iSides; iSide++)
	{
		const float fAround = TWO_PI * (float)iSide / (float)iSides;
		const Vector3 vOut(GameMath::Cos(fAround), 0.0f, GameMath::Sin(fAround));
		for(int iPart = 0; iPart <= iThicknessSides; iPart++)
		{
			const float fPart = TWO_PI * (float)iPart / (float)iThicknessSides;
			const Vector3 vNormal = vOut * GameMath::Cos(fPart) + Vector3(0.0f, GameMath::Sin(fPart), 0.0f);
			this->AddVertex(vOut * fRadius + vNormal * fThickness, vNormal, 4.0f * (float)iSide / (float)iSides,
				(float)iPart / (float)iThicknessSides);
		}
	}
	for(int iSide = 0; iSide < iSides; iSide++)
	{
		for(int iPart = 0; iPart < iThicknessSides; iPart++)
		{
			const int iFirst = iSide * (iThicknessSides + 1) + iPart;
			this->AddQuad(iFirst, iFirst + 1, iFirst + iThicknessSides + 2, iFirst + iThicknessSides + 1);
		}
	}
}

//In squares and not two large triangles, because each vertex has its own light, and the texture can not repeat too often in one.
void Mesh::CreatePlane(float fSize, int iCells)
{
	this->Clear();
	const Vector3 vUp(0.0f, 1.0f, 0.0f);
	for(int iZ = 0; iZ <= iCells; iZ++)
	{
		for(int iX = 0; iX <= iCells; iX++)
		{
			const Vector3 vAt(fSize * ((float)iX / (float)iCells - 0.5f), 0.0f, fSize * ((float)iZ / (float)iCells - 0.5f));
			this->AddVertex(vAt, vUp, (float)iX, (float)-iZ);
		}
	}
	for(int iZ = 0; iZ < iCells; iZ++)
	{
		for(int iX = 0; iX < iCells; iX++)
		{
			const int iFirst = iZ * (iCells + 1) + iX;
			this->AddQuad(iFirst, iFirst + 1, iFirst + iCells + 2, iFirst + iCells + 1);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Mesh::Load(const char *sPath)
{
	this->Clear();
	SYSFILEINFO Info;
	File Input(sPath, FILE_READ);
	if(!Input.IsOpen() || !FileSystem::GetFileInfo(sPath, &Info))
	{
		this->sError = "The file could not be opened";
		return false;
	}
	if(Info.uSize > OBJ_MAX_FILE)
	{
		this->sError = "The file is too large";
		return false;
	}
	char *sText = (char *)malloc(Info.uSize + 1);
	if(!sText)
	{
		this->sError = "Not enough memory";
		return false;
	}
	const uint uRead = Input.Read(sText, (uint)Info.uSize);
	bool bLoaded = false;
	if(uRead == Info.uSize)
	{
		bLoaded = this->LoadMemory(sText, uRead);
	}
	else{
		this->sError = "The file could not be read";
	}
	free(sText);
	return bLoaded;
}

bool Mesh::LoadMemory(const char *sText, uint uSize)
{
	this->Clear();
	ObjReader Reader;
	this->sError = Reader.Read(sText, uSize, this);
	if(this->sError[0])
	{
		this->Clear();
		return false;
	}
	return true;
}

void Mesh::Fit(float fSize)
{
	if(!this->iVertices)
	{
		return;
	}
	Vector3 vMin = this->pVertices[0].vPosition;
	Vector3 vMax = vMin;
	for(int iVertex = 1; iVertex < this->iVertices; iVertex++)
	{
		const Vector3 vAt = this->pVertices[iVertex].vPosition;
		vMin = Vector3(GameMath::Min(vMin.fX, vAt.fX), GameMath::Min(vMin.fY, vAt.fY), GameMath::Min(vMin.fZ, vAt.fZ));
		vMax = Vector3(GameMath::Max(vMax.fX, vAt.fX), GameMath::Max(vMax.fY, vAt.fY), GameMath::Max(vMax.fZ, vAt.fZ));
	}
	const Vector3 vSides = vMax - vMin;
	const float fLongest = GameMath::Max(vSides.fX, GameMath::Max(vSides.fY, vSides.fZ));
	const Vector3 vMiddle = (vMin + vMax) * 0.5f;
	for(int iVertex = 0; iVertex < this->iVertices && fLongest > 0.0f; iVertex++)
	{
		this->pVertices[iVertex].vPosition = (this->pVertices[iVertex].vPosition - vMiddle) * (fSize / fLongest);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
