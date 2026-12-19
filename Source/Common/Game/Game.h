////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_GAME_H_
#define _GAME_GAME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Game library: what games need on top of the Forms library. A program that uses it names the folder in its
        Build.bat, with the ones that it needs itself:

        BuildProgram.bat "%~dp0" NAME Forms Imaging Game

        GameMath.h     Sines, square roots, vectors and random numbers.
        GameView.h     A control that draws a frame at a time, and knows which keys are down and how the mouse moved.
        SpriteSheet.h  Many small pictures in one file, like the steps of an animation or a deck of cards.
        Texture.h      A picture for a wall or a 3D object, that repeats.
        SnakeArt.h     Draws a snake, for Snake and Rattler Race.
        WorkerPool.h   Splits work over all CPUs.
        GameData.h     Best times, high scores and settings, kept on the disk.
    Objects in three dimensions are in "../Game3D".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"

#include "GameMath.h"
#include "WorkerPool.h"
#include "SpriteSheet.h"
#include "Texture.h"
#include "GameData.h"
#include "GameView.h"
#include "SnakeArt.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
