////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PIPEDPROGRAM_H_
#define _API_PIPEDPROGRAM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Starts an application and reads what it prints, which then does not go to a screen:

        PipedProgram Program;
        char sText[512];
        uint uBytes;
        if(Program.Start(sPath, "127.0.0.1 1") == PROGRAM_EXITED)
        {
            while((uBytes = Program.Read(sText, sizeof(sText))) != 0 && uBytes != PIPE_TIMEOUT && uBytes != PIPE_ERROR)
            {
                //uBytes characters, without a null at the end.
            }
            uint uResult = Program.Close(&iExitCode);
        }

    It also gets the text of the applications that this one runs. When this process exits, so does the other one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PipedProgram {
public:
	PipedProgram(void);
	~PipedProgram(void);	//Terminates the process if it still runs.

	//Returns PROGRAM_EXITED if it started, like StartProgram(). It gets the input from GetPipeInput(), at most PIPE_MAX_INPUT bytes.
	uint Start(const char *sPath, const char *sArguments, const void *pInput = NULL, uint uInputBytes = 0);

	//The bytes read, 0 when the process exited and all was read, PIPE_TIMEOUT if the time was up or CTRL+C came, or PIPE_ERROR.
	uint Read(void *pOut, uint uBytes, uint uTimeout = WAIT_FOREVER);

	//How it ended, a PROGRAMRESULT. PROGRAM_RUNNING if it had not: then this ends it.
	uint Close(int *pExitCode = NULL);

	uint Id(void) const { return this->uId; }	//0 if there is none.

private:
	//Not copied: two objects would close the same application.
	PipedProgram(const PipedProgram &);
	PipedProgram &operator=(const PipedProgram &);

	uint uId;
};

//For the application that was started: takes the next bytes of its input. 0 at the end, or if there is none.
uint GetPipeInput(void *pOut, uint uBytes);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
