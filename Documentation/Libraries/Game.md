# Game: what games need

`Source/Common/Game`, on top of [Forms](../Forms/README.md): a control that draws all the time, keys that are held down, sprites, math, work on
all CPUs, and high scores. Name `Forms Imaging Game` in the `Build.bat`. [Game3D](Game3D.md) adds objects in three dimensions.

```cpp
#include "../../../Common/STDLib.H"
#include "../../../Common/Game/Game.h"

class BallView : public GameView {
public:
	BallView(void) : vBall(320.0f, 200.0f)
	{
		this->SetResolution(640, 400);
	}

protected:
	virtual void OnUpdate(float fSeconds)
	{
		const float fWay = 300.0f * fSeconds;		//Pixels for each second, however many frames there are.
		this->vBall.fX += fWay * (this->IsKeyDown(KEY_ARROWRIGHT) - this->IsKeyDown(KEY_ARROWLEFT));
		this->vBall.fY += fWay * (this->IsKeyDown(KEY_ARROWDOWN) - this->IsKeyDown(KEY_ARROWUP));
	}

	virtual void OnRender(Painter *pPainter)
	{
		pPainter->FillRect(0, 0, this->ViewWidth(), this->ViewHeight(), RGB(20, 30, 60));
		pPainter->FillCircle(GameMath::Round(this->vBall.fX), GameMath::Round(this->vBall.fY), 12, RGB(255, 200, 40));
	}

private:
	Vector2 vBall;
};

class BallForm : public Form {
public:
	BallForm(void)
	{
		this->SetText("Ball");
		this->SetClientSize(640, 400);
		this->View.SetBounds(0, 0, 640, 400);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Add(&this->View);
		this->View.Focus();
		this->View.Start();
	}

private:
	BallView View;
};

extern "C" int ProgramMain(void)
{
	BallForm Main;
	return Application::Run(&Main);
}
```

The games show the rest: [the games that come with TediOS](../Guide/Programs.md#games). Each has its rules in a class without any
drawing, which makes them easy to test.

## GameView

A [Control](../Controls/Control.md) that is drawn again 60 times a second.

| Member | What it does |
|---|---|
| `OnUpdate(fSeconds)` | Virtual: moves everything. `fSeconds` is the time since the last frame, at most `GAMEVIEW_MAX_STEP` (0.1) |
| `OnRender(pPainter)` | Virtual: draws all of it |
| `Pixels()` | For `OnRender()`: the picture itself, `ViewWidth()` * `ViewHeight()` of 0x00RRGGBB |
| `Start()`, `Stop()`, `IsRunning()` | Stopped at first. The last frame stays after `Stop()` |
| `RenderNow()` | Draws one frame, for a game that only changes after a move |
| `SetResolution(iWidth, iHeight)` | A picture with this size, stretched to the control with black bars. 0, 0 is the size of the control |
| `SetFrameRate(iFrames)` | For each second, 0 is as many as possible |
| `FramesPerSecond()` | In the last second |
| `IsKeyDown(uKey)` | A `KEY_*` is held down. For what one press does, use `OnKeyDown()` like in every control |
| `DrawMessage(pPainter, sTitle, sText)` | Large text in the middle and a line below it, on a dark band: for a pause or the end of a game |
| `HasKeyboard()` | `false` while another window is active: time for a pause |
| `CaptureMouse()`, `ReleaseMouse()`, `IsMouseCaptured()` | Hides the pointer, to look around with the mouse. Clicks still come to this control. Let Esc release it |
| `MouseMoveX()`, `MouseMoveY()` | How far the captured mouse moved since the last frame |
| `ToViewX(iX)`, `ToViewY(iY)` | A place of a mouse event as one in the picture |

Under Hyper-V there are about 64 frames a second at most, because its timer only comes that often.

## GameMath, Vector2 and Random

Angles are in radians: `PI` is half a turn, `TWO_PI` a whole one.

| Member | What it does |
|---|---|
| `Sin`, `Cos`, `Tan`, `Atan2`, `Sqrt` | With `float`. About a hundred cycles each |
| `Round`, `Floor` | To an `int`, the nearest or the one below |
| `Abs`, `Min`, `Max`, `Clamp` | For `int` and `float` |
| `Lerp(fFrom, fTo, fPart)` | Between two values, 0 to 1 |
| `WrapAngle(fAngle)` | The same direction, from -PI to PI |
| `Shade(uColor, uLight)` | Darker: 256 is the color as it is, 0 black |
| `MixColors(uFrom, uTo, uPart)` | Between two colors, 0 to 256 |

`Vector2` is a place or a direction, with `fX` and `fY`: `+`, `-`, `*`, `Dot()`, `Length()`, `Normalized()`, `Rotated(fAngle)`, `Angle()` and
`Vector2::FromAngle(fAngle)`.

`Random` gives other numbers every time, or with `Random(uSeed)` and `SetSeed(uSeed)` always the same: `Next()` is any number,
`Range(iMin, iMax)` includes both, `Float()` is below 1, `Chance(iPercent)` is a `bool`, and `Shuffle(pItems, iCount)` mixes an array of `int`.

### Optimization and SSE

Programs are compiled without optimization. For a file that works on many pixels, put `#pragma GCC optimize ("O2")` at its top, before
the includes. Small functions in a header need `GAME_INLINE` instead of `inline` then, or they are still called.

SSE calculates four values at once. `Source\Apps\Racer\Source\Raster.cpp` shows how to use it:

- `#pragma GCC target ("sse2,fpmath=sse")` goes after the other one, at the top of the file.
- Put `#define _MM_MALLOC_H_INCLUDED` before `#include <emmintrin.h>`.
- A function that other files call, like `OnRender()` or the one of a `WorkerPool`, needs `__attribute__((force_align_arg_pointer))`.
- Look at [`GetCpuFeatures()`](../API/Threads.md#functions) at the start, and say so if the CPU has no SSE2.

## SpriteSheet

Many pictures of one size in one file, numbered from left to right and top to bottom.

| Member | What it does |
|---|---|
| `Load(sPath, iFrameWidth, iFrameHeight)` | A PNG or BMP. `false`: `ErrorText()` says why |
| `LoadMemory(pData, uSize, iFrameWidth, iFrameHeight)` | The bytes of such a file |
| `Create(iFrameWidth, iFrameHeight, iColumns, iRows = 1)` | Transparent, to draw on with `Picture()` |
| `Draw(pPainter, iFrame, iX, iY, uOpacity = 255)` | One of them |
| `Draw(pPainter, iFrame, rTarget, uOpacity = 255)` | Stretched |
| `Count()`, `FrameWidth()`, `FrameHeight()`, `FrameRect(iFrame)` | What it has |

## Texture

A picture that repeats, for walls and [3D objects](Game3D.md). Its sides are powers of two, up to `TEXTURE_MAX_SIZE` (1024). Other pictures are
made smaller.

| Member | What it does |
|---|---|
| `Load(sPath)`, `Create(pImage)` | From a file or an [Image](Imaging.md) |
| `Create(pImage, rPart)` | Only a part, for a file with many textures |
| `Create(iWidth, iHeight, uColor = 0)` | To draw on with `Pixels()` |
| `GetPixel(iX, iY)` | Any place, also outside |
| `Width()`, `Height()`, `WidthBits()`, `HeightBits()` | `Width()` is `1 << WidthBits()` |

## WorkerPool

`Run(pProc, pContext, iCount)` calls a function for every number from 0 to `iCount - 1`, on all CPUs at once, and returns when all are done. Each
number may only change what belongs to it, like one band of a picture, and can not use the forms. `SetThreads(iThreads)` sets how many CPUs
it uses, 0 for all, and `Threads()` tells it. The most is `WORKERS_MAX` (15) and the caller.

`Run()` wakes all its threads with one system call, since every system call waits in line for the first CPU.

Waking the other CPUs takes time too, about a tenth of a millisecond. For work that is much shorter than a millisecond, use fewer of them.
In [Racer](../Guide/Programs.md#racer), a picture takes 16 ms with one CPU, 8 with two and 5 with four.

## SnakeArt

Draws a snake that moves smoothly from cell to cell, for Snake and Rattler Race. The games have the rules, this is only how it looks.

| Member | What it does |
|---|---|
| `SnakeArt(uColor, uDark)` | The colors, from the head to the end |
| `Draw(pPainter, pCells, iLength, pOldTail, pGoing, fPart, fTime, uLook)` | `pCells` starts with the head. `fPart` is how much of the last step it has moved. `SNAKELOOK_ALIVE`, `SNAKELOOK_DEAD` or `SNAKELOOK_BLINK` |
| `DrawApple(pPainter, pCell, uColor)` | An apple |
| `Middle(iCell)` | The middle of a cell in the picture. A cell has `SNAKE_CELL_SIZE` (20) pixels |

## Scores and settings

[AppSettings](../API/Settings.md) keeps them. It is part of the API, so every program can use it, not only games. Files that a game comes
with, like pictures, go into `FileSystem\AppData\<game>` of the source.
