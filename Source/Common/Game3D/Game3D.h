////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME3D_GAME3D_H_
#define _GAME3D_GAME3D_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Game3D library: objects made of triangles, with textures, light and a camera. The CPUs do all the work, each
        draws a part of the picture. An application that uses it names the directory in its Build.bat, with the Game library:

        BuildApplication.bat "%~dp0" NAME Forms Imaging Game Game3D

        Math3D.h      Vector3 and Matrix3D.
        Mesh.h        An object: boxes, spheres, rings and planes, OBJ files, or your own triangles.
        ObjReader.h   Reads OBJ files, for Mesh.
        Renderer3D.h  Draws them.

    X is to the right, Y is up and Z is forward, away from a camera that has not been turned. The units are up to the
        application, a meter for example.
    A game with a flat floor and straight walls, like a maze, does not need this: see the Maze application, which is a lot
        faster because it draws a wall for each column of the screen.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Game/Game.h"

#include "Math3D.h"
#include "Mesh.h"
#include "Renderer3D.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
