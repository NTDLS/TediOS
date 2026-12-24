////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_TEXTINPUT_H_
#define _API_TEXTINPUT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Text from a file, or from the input of this process, as in "type a.txt | sort". For applications that can do both:

        TextInput Input;
        const char *sLine;
        uint uLength;
        if(Input.Open(sPath))		//NULL for the input
        {
            while((sLine = Input.ReadLine(&uLength)) != NULL)
            {
                //Without its end, but with a null.
            }
        }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"
#include "File.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEXTINPUT_BUFFER	16384

class TextInput {
public:
	TextInput(void);
	~TextInput(void);

	//A complete path, or NULL for the input of this process. False if it can not be opened, see FileSystem::LastErrorText(), or if there is
	//	no input: nothing was typed before the "|" then.
	bool Open(const char *sPath);
	uint Read(void *pOut, uint uBytes);			//The bytes read, 0 at the end or when CTRL+C came. Do not mix it with ReadLine().

	//The next line, NULL at the end. It can have any length, also nulls, and stays until the next call.
	const char *ReadLine(uint *pLength);
	bool Failed(void) const { return this->bFailed; }	//The end came too early: it could not be read, or there was no memory.

private:
	TextInput(const TextInput &);
	TextInput &operator=(const TextInput &);
	bool AddToLine(const char *pText, uint uBytes);

	File Source;
	bool bPipe;
	bool bFailed;
	char *pBuffer;
	uint uFilled;
	uint uPosition;
	char *pLine;
	uint uLineSize;
	uint uLineLength;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
