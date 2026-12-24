# Game3D: objects made of triangles

`Source/Common/Game3D`: meshes with textures, light and a camera. The CPUs do all the work, in bands of the picture. Name
`Forms Imaging Game Game3D` in the `Build.bat`. This is nearly the application `cube`, and `demo3d` is a larger example.

```cpp
#include "../../../Common/STDLib.H"
#include "../../../Common/Game3D/Game3D.h"

class CubeView : public GameView {
public:
	CubeView(void)
	{
		this->fAngle = 0.0f;
		this->Cube.CreateBox(2.0f, 2.0f, 2.0f);
		this->Scene.SetBackground(RGB(30, 60, 120), RGB(160, 190, 220));
	}

protected:
	virtual void OnUpdate(float fSeconds) { this->fAngle += fSeconds; }

	virtual void OnRender(Painter *pPainter)
	{
		this->Scene.Begin(this->Pixels(), this->ViewWidth(), this->ViewHeight());
		this->Scene.LookAt(Vector3(0.0f, 2.0f, -5.0f), Vector3(0.0f, 0.0f, 0.0f));
		this->Scene.Draw(&this->Cube, Matrix3D::RotateY(this->fAngle), RGB(230, 120, 40));
		this->Scene.End();
	}

private:
	Renderer3D Scene;
	Mesh Cube;
	float fAngle;
};

class CubeForm : public Form {
public:
	CubeForm(void)
	{
		this->SetText("Cube");
		this->SetClientSize(480, 360);
		this->View.SetBounds(0, 0, 480, 360);
		this->Add(&this->View);
		this->View.Start();
	}

private:
	CubeView View;
};

extern "C" int ApplicationMain(void)
{
	CubeForm Main;
	return Application::Run(&Main);
}
```

X is to the right, Y up and Z forward. A game with a flat floor and straight walls is faster with one ray for each column of the picture,
like `MazeRenderer` in `Source/Apps/Maze`.

## Renderer3D

| Member | What it does |
|---|---|
| `Begin(pPixels, iWidth, iHeight)` | Starts a picture, usually that of a [GameView](Game.md#gameview) |
| `SetCamera(vPosition, fYaw, fPitch)` | Where it is, turned to the right and up. 0, 0 looks along Z |
| `LookAt(vPosition, vTarget)` | The same, towards a place |
| `SetFieldOfView(fAngle)` | From the left to the right edge |
| `SetBackground(uTop, uBottom)` | Two colors, mixed in between |
| `SetLight(vFrom, fAmbient)` | The direction that the light comes from, and the light everywhere, 0 to 1 |
| `Draw(pMesh, mWorld, pTexture)`, `Draw(pMesh, mWorld, uColor)` | An object. The order does not matter |
| `End()` | Draws all of it. Meshes and textures may not change before that |
| `TriangleCount()` | Those in the picture |
| `Workers()` | Its [WorkerPool](Game.md#workerpool), to choose the number of CPUs |

## Mesh

`CreateBox(fWidth, fHeight, fDepth)`, `CreateSphere(fRadius, iSides)`, `CreateRing(fRadius, fThickness, iSides, iThicknessSides)` and
`CreatePlane(fSize, iCells)` replace what was there. For another shape, `Clear()` it, then call `AddVertex(vPosition, vNormal, fU, fV)`, which
returns an index, and `AddTriangle(iA, iB, iC)` or `AddQuad(iA, iB, iC, iD)`. The normals say which side is the outside, and only that is drawn. `VertexCount()`, `TriangleCount()`, `Vertices()` and `Triangles()` are what it has.

### Models from files

```cpp
if(!this->Model.Load("C:\\AppData\\MyGame\\Ship.obj"))
{
	MessageBox::Show(this, this->Model.ErrorText(), "MyGame", MB_OK, ICON_ERROR);
}
this->Model.Fit(2.0f);
```

| Function | What it does |
|---|---|
| `Load(sPath)` | Reads an OBJ file of up to 32 MB. `false` if that failed, and the mesh is empty then |
| `LoadMemory(sText, uSize)` | The same for a file that is in memory. There does not have to be a zero at the end |
| `ErrorText()` | Why it failed, `""` if it worked |
| `Fit(fSize)` | Moves the middle to (0, 0, 0) and makes the longest side `fSize` long. Models come in all sizes and places |

- The file has the shape and the places in the texture. Load the picture itself with a [Texture](Game.md#texture).
- A mesh has one texture: materials (`.mtl` files) are skipped, and so are groups, lines and curves. There is no animation.
- A file without normals gets them: edges of less than 60 degrees look round, the others sharp.
- Faces with more than three corners become triangles. Faces with a dent in them can come out wrong: let the 3D application make triangles.
- In the file Z goes towards the viewer, and here away. Loading turns that around, so the model is not a mirror image.

The application `modelview` displays any OBJ file.

## Vector3 and Matrix3D

`Vector3` is like [Vector2](Game.md#gamemath-vector2-and-random), with `fZ` and `Cross()`. `Matrix3D` says how an object is turned and moved, put
together from right to left:

```cpp
Matrix3D mWorld = Matrix3D::Translate(0.0f, 1.0f, 5.0f) * Matrix3D::RotateY(fAngle);	//First turned, then moved.
```

It has `Translate()`, `Scale()`, `RotateX()`, `RotateY()` and `RotateZ()`. `Point()` and `Direction()` use it for one vector.
