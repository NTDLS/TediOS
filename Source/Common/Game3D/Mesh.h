////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME3D_MESH_H_
#define _GAME3D_MESH_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Mesh: the triangles of an object, around (0, 0, 0). Make one with a Create...() function, read it from an OBJ file with Load(),
        or add your own:

            const int iFirst = this->Roof.AddVertex(Vector3(0.0f, 1.0f, 0.0f), vNormal, 0.5f, 0.0f);
            ...
            this->Roof.AddTriangle(iFirst, iFirst + 1, iFirst + 2);

    A normal is the direction that the surface faces, with a length of 1. Vertices with the same normal on both sides of
        an edge make it look round. U and V are the place in the texture, from 0 to 1 for all of it.
    Only the outside of a triangle is drawn: the side that its normals are on.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Math3D.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Vertex3D {
	Vector3 vPosition;
	Vector3 vNormal;
	float fU;
	float fV;
} VERTEX3D;

class Mesh {
public:
	Mesh(void);
	~Mesh(void);

	void Clear(void);
	int AddVertex(const Vector3 &vPosition, const Vector3 &vNormal, float fU, float fV);	//Returns its index.
	void AddTriangle(int iA, int iB, int iC);			//In any order: the normals say which side is the outside.
	void AddQuad(int iA, int iB, int iC, int iD);		//Around its edge.

	//These replace what was there.
	void CreateBox(float fWidth, float fHeight, float fDepth);		//All of the texture on each side.
	void CreateSphere(float fRadius, int iSides = 24);
	void CreateRing(float fRadius, float fThickness, int iSides = 32, int iThicknessSides = 16);	//A torus, lying flat.
	//Flat and facing up, of iCells * iCells squares with the texture on each.
	void CreatePlane(float fSize, int iCells);

	//An OBJ file, see ObjReader.h. False: it is empty then, and ErrorText() says why.
	bool Load(const char *sPath);
	bool LoadMemory(const char *sText, uint uSize);
	const char *ErrorText(void) const { return this->sError; }
	void Fit(float fSize);		//Moves the middle to (0, 0, 0), and makes the longest side this long.

	int VertexCount(void) const { return this->iVertices; }
	int TriangleCount(void) const { return this->iTriangles; }
	const VERTEX3D *Vertices(void) const { return this->pVertices; }
	const int *Triangles(void) const { return this->pTriangles; }	//Three indexes of vertices for each.

private:
	//Not copied: two objects would free the same triangles.
	Mesh(const Mesh &);
	Mesh &operator=(const Mesh &);

	VERTEX3D *pVertices;
	int iVertices;
	int iMaxVertices;
	int *pTriangles;
	int iTriangles;
	int iMaxTriangles;
	const char *sError;			//Of the last Load...(), "" if it worked.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
