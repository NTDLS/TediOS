////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME3D_OBJREADER_H_
#define _GAME3D_OBJREADER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ObjReader: reads the text of an OBJ file into a Mesh, for Mesh::Load(). Nearly every 3D application can save this format:

            v 1.0 0.0 0.0           A position, with its X, Y and Z.
            vt 0.5 0.5              A place in the texture. 0 0 is at its bottom left.
            vn 0.0 1.0 0.0          A normal.
            f 1/1/1 2/2/1 3/3/1     A face: position/texture/normal of each corner, counted from 1. Negative numbers count back
                                        from the last one. Faces with more corners become triangles.

    Without normals, it makes them: edges of less than 60 degrees look round, and the others sharp.
    Z is turned around, because it goes away from the camera here and towards it in these files. Materials, groups and lines
        are skipped: a mesh has one texture.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Mesh.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define OBJ_MAX_FILE	(32 * 1024 * 1024)

class ObjReader {
public:
	ObjReader(void);
	~ObjReader(void);

	const char *Read(const char *sText, uint uSize, Mesh *pMesh);	//"" if it worked, else what is wrong.

private:
	//One corner of a triangle, with indexes from 0. -1 for what it does not have.
	typedef struct _tag_Obj_Corner {
		int iPosition;
		int iTexture;
		int iNormal;
		int iNext;							//Another corner at the same position, -1 for none.
	} CORNER;

	//A vertex that the mesh has already.
	typedef struct _tag_Obj_Made {
		int iTexture;
		int iNext;							//Another one at the same position.
	} MADE;

	ObjReader(const ObjReader &);
	ObjReader &operator=(const ObjReader &);

	template <typename TYPE> static bool MakeRoom(TYPE **pItems, int iCount, int *pMax);
	bool IsWord(const char *sWord);
	void SkipSpaces(void);
	void SkipLine(void);
	float ReadNumber(void);
	bool ReadIndex(int iCount, int *pOut);
	bool ReadVector(Vector3 **pItems, int *pCount, int *pMax);
	bool ReadFace(void);
	Vector3 FaceNormal(int iCorner) const;
	Vector3 MakeNormal(int iCorner) const;
	bool MakeMesh(Mesh *pMesh);

	const char *pText;						//Where it is, and the end.
	const char *pEnd;
	const char *sError;

	Vector3 *pPositions;
	int iPositions;
	int iMaxPositions;
	Vector3 *pPlaces;						//In the texture, fZ is not used.
	int iPlaces;
	int iMaxPlaces;
	Vector3 *pNormals;
	int iNormals;
	int iMaxNormals;
	CORNER *pCorners;						//Three for each triangle.
	int iCorners;
	int iMaxCorners;
	int *pFirstCorner;						//The first corner at each position.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
