# Graphics

`API/Graphics.h`. The whole screen, for a game or something else without forms. For a normal application, [Forms](../Forms/README.md) is easier.

Draw in memory of your own, and display it with `Draw()`. Pixels are `0x00RRGGBB`, whatever the screen has.

```cpp
#include "../../../Common/Application/API.h"

extern "C" int ApplicationMain(void)
{
	const uint uWidth = 640;
	const uint uHeight = 480;
	uint *pPixels = (uint *)malloc(uWidth * uHeight * sizeof(uint));
	if(!pPixels || !Graphics::Start(uWidth, uHeight))
	{
		return 1;
	}
	KEYPRESS Key;
	for(uint uFrame = 0; !Keyboard::KillCommand() && !Keyboard::TryGetKey(&Key); uFrame++)
	{
		for(uint uY = 0; uY < uHeight; uY++)
		{
			for(uint uX = 0; uX < uWidth; uX++)
			{
				pPixels[uY * uWidth + uX] = ((uX & 0xFF) << 16) | ((uY & 0xFF) << 8) | (uFrame & 0xFF);
			}
		}
		Graphics::Draw(pPixels, 0, 0, uWidth, uHeight);
		Sleep(10);
	}
	Graphics::Stop();
	free(pPixels);
	return 0;
}
```

| Member | What it does |
|---|---|
| `GetMode(uIndex, &Mode)` | The sizes that the screen has, from 0. `false` after the last |
| `Start(uWidth, uHeight)` | Goes to one of these sizes. `false` if it does not have it |
| `Stop()` | Back to text. Also happens when the process exits |
| `Draw(pPixels, uX, uY, uWidth, uHeight)` | Displays a part of the image. `pPixels` is always the image of the whole screen |
| `GetFont(pOut)` | The font of the BIOS, `GRAPHICS_FONT_BYTES` (4096) in size |

| Member of `GRAPHICSMODE` | Meaning |
|---|---|
| `uWidth`, `uHeight` | In pixels |
| `uBitsPerPixel` | 15, 16, 24 or 32. The kernel converts the colors |

640 x 480, 800 x 600 and 1024 x 768 are usually there. `Canvas::PickMode()` of the [UI library](../Libraries/UI.md) picks the largest one, and
`Canvas` draws text, lines and circles.

The font has 256 characters of `GRAPHICS_FONT_WIDTH` (8) x `GRAPHICS_FONT_HEIGHT` (16) pixels. Each has a byte for every line, the highest bit
is the pixel on the left: character `c` starts at `uFont[c * GRAPHICS_FONT_HEIGHT]`.

On a desktop, an application gets the whole screen when *Cmd* starts it. An application that is on the desktop itself can not use this.
