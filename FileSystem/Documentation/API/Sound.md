# Sound

`API/Sound.h`. Plays samples. The kernel adds up what all applications play, so any number of them can be heard at once.

It is played by the sound card, if there is a [driver](../Kernel/Drivers.md#sound) for it, or by the PC that is connected to
[`rdpserv`](../Guide/Applications.md#rdpserv). Without both everything works the same and takes the same time, but nobody hears it.

To play a WAV file, use the [Sound library](../Libraries/Sound.md).

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/STDLib.H"

//One second of a low buzz.
extern "C" int ApplicationMain(void)
{
	SoundStream Stream;
	short Samples[441 * SOUND_CHANNELS];	//A hundredth of a second.
	for(uint uFrame = 0; uFrame < 441; uFrame++)
	{
		const short iSample = (uFrame % 294 < 147) ? 3000 : -3000;
		Samples[uFrame * SOUND_CHANNELS] = iSample;			//Left.
		Samples[uFrame * SOUND_CHANNELS + 1] = iSample;		//Right.
	}
	if(!Stream.Open())
	{
		return 1;
	}
	for(uint uTurn = 0; uTurn < 100 && Stream.Write(Samples, 441); uTurn++) { }
	Stream.Finish();
	return 0;
}
```

A *frame* is one sample for the left side and one for the right, each a `short`. There are always `SOUND_RATE` frames in a second, 44,100.
`SOUND_FRAMES(uMilliseconds)` is how many there are in a time.

## SoundStream

| Function | What it does |
|---|---|
| `Open(uMilliseconds)` | With a buffer for that long, 200 by default and at most 5000. `false` without memory, or with 64 streams in the system |
| `OpenFrames(uFrames)` | The same, for an exact number of frames |
| `Write(pIn, uFrames)` | Waits until there is room for all of them. `false` after Ctrl+C |
| `TryWrite(pIn, uFrames)` | Takes as many as there is room for now, and returns that number. For an application that must not wait, like one with forms: a [Timer](../Controls/Timer.md) can fill the stream |
| `Finish()` | Waits until everything was played. `false` after Ctrl+C |
| `Pending()` | Frames that were not played yet |
| `SetVolume(uVolume)` | 0 to 100, only of this stream |
| `Pause(bPause)` | `true` stops for now, `false` goes on |
| `Clear()` | Forgets what was not played yet |
| `Close()` | The same, and ends the stream. The destructor does it too |
| `CloseLater()` | Ends it when everything was played, without waiting for that |

When the application ends, its streams end too, also those of `CloseLater()`. When a stream runs empty there is silence, and it goes on with the next `Write()`.

## Everything together

| Function | What it does |
|---|---|
| `Sound::SetVolume(uVolume, bMuted)` | The volume of the system, 0 to 100. The [taskbar](../Guide/Desktop.md#volume) has it too, and `play volume` |
| `Sound::GetState(&State)` | A `SYSSOUNDSTATE`: `uVolume`, `bMuted`, `uStreams` that are open, `uListener`, the process that listens or 0, and `sCard`, the name of the sound card or `""` |
| `Sound::Listen(bAlone)` | From now on this application gets everything that is played. With `bAlone` the sound card is silent meanwhile, because somebody hears it at another place. `false` if another one listens |
| `Sound::Read(pOut, uFrames)` | What was played since the last time, at most that many frames. Silence too, so that is `SOUND_RATE` frames in each second. It does not wait. Read at least twice in a second: older sound is lost |
| `Sound::StopListening()` | Ends it. This also happens when the application ends |

`play record` is a short example of the last three.

The volume is not linear, because ears are not: 50 is a quarter of the size of the samples, and sounds about half as loud. Sounds that are too loud together are cut off at the largest
value of a `short`.
