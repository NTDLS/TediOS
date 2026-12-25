////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOUND_WAVEFILE_H_
#define _SOUND_WAVEFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    WaveFile: reads a WAV file, as the frames that a SoundStream takes. PCM with 8, 16, 24 or 32 bits, or float, with any number of channels up to 8 and
        any rate. The file is read as it is needed, so it can be of any length.

            WaveFile Wave;
            SoundStream Stream;
            short Samples[1024 * SOUND_CHANNELS];
            uint uFrames;
            if(Wave.Open(sPath) && Stream.Open())
            {
                while((uFrames = Wave.Read(Samples, 1024)) != 0 && Stream.Write(Samples, uFrames)) { }
                Stream.Finish();
            }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class WaveFile {
public:
	WaveFile(void);
	~WaveFile(void);

	bool Open(const char *sPath);					//A complete path. False: ErrorText() says why.
	void Close(void);
	const char *ErrorText(void) const { return this->sError; }

	uint Read(short *pOut, uint uFrames);			//Fewer only at the end, then 0.
	bool Seek(uint uFrame);							//As they are played, not as they are in the file.
	uint Position(void) const { return this->uPosition; }
	uint Frames(void) const { return this->uFrames; }	//All of it, SOUND_RATE in a second.

	//What is in the file.
	uint Rate(void) const { return this->uRate; }
	uint Channels(void) const { return this->uChannels; }
	uint Bits(void) const { return this->uBits; }

private:
	//Not copied: two objects would free the same buffer.
	WaveFile(const WaveFile &);
	WaveFile &operator=(const WaveFile &);

	bool Fail(const char *sText);
	bool ReadHeader(void);
	bool ReadFormat(uint uBytes);
	short Sample(const byte *pIn) const;
	bool Frame(uint uFrame, short *pOut);			//Of the file.

	File Data;
	const char *sError;
	uint uRate;
	uint uChannels;
	uint uBits;
	bool bFloat;
	uint uFrameBytes;
	ui64 uStart;									//Of the samples in the file.
	uint uFileFrames;
	uint uFrames;
	uint uPosition;
	byte *pBuffer;									//Of the file, the frames from uBuffered.
	uint uBuffered;
	uint uInBuffer;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
