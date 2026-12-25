# Sound

WAV files, on top of [`SoundStream`](../API/Sound.md). Name `Sound` in the `Build.bat`.

## SoundEffect

`Sound/SoundEffect.h`. A short sound that is read once and played often, like in a game. `Play()` does not wait, and the same sound can play several times at once.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/Sound/SoundEffect.h"

extern "C" int ApplicationMain(void)
{
	SoundEffect Won;
	Won.Load("Minesweeper", "Won.wav");		//AppData\Minesweeper\Won.wav
	Won.Play();
	Sleep(2000);							//It ends with the application.
	return 0;
}
```

| Function | What it does |
|---|---|
| `Load(sApplication, sFile)` | A file in the directory of the application in `AppData` |
| `Load(sPath)` | A complete path. `false` if it can not be read. Of a long file, only the first 5 seconds are taken |
| `Play(uVolume)` | 0 to 100, 100 by default. Without a file, or with too many sounds, there is just nothing to hear |

A game does not have to check anything: without its files it is silent.

## WaveFile

`Sound/WaveFile.h`. Reads a WAV file of any length a piece at a time, as `SoundStream` needs it: any number of samples in a second becomes 44,100, and
one channel becomes two.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/Sound/WaveFile.h"

extern "C" int ApplicationMain(void)
{
	WaveFile Wave;
	SoundStream Stream;
	short Samples[1024 * SOUND_CHANNELS];
	uint uFrames;
	if(!Wave.Open("C:\\AppData\\Minesweeper\\Won.wav") || !Stream.Open())
	{
		return 1;
	}
	while((uFrames = Wave.Read(Samples, 1024)) != 0 && Stream.Write(Samples, uFrames)) { }
	Stream.Finish();
	return 0;
}
```

| Function | What it does |
|---|---|
| `Open(sPath)` | A complete path. `false`: `ErrorText()` says why |
| `Read(pOut, uFrames)` | The next frames. Fewer only at the end, then 0 |
| `Seek(uFrame)`, `Position()`, `Frames()` | The place, and how many there are, as they are played |
| `Rate()`, `Channels()`, `Bits()` | What is in the file |
| `Close()` | The destructor does it too |

It knows samples of 8, 16, 24 and 32 bits, and 32 bits with a floating point. Compressed files are not supported, and neither are MP3 files.
