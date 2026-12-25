////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PIPEDPROCESS_H_
#define _API_PIPEDPROCESS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Starts an application and reads what it prints, which then does not go to a screen:

        PipedProcess Process;
        char sText[512];
        uint uBytes;
        if(Process.Start(sPath, "127.0.0.1 1") == PROCESS_EXITED)
        {
            while((uBytes = Process.Read(sText, sizeof(sText))) != 0 && uBytes != PIPE_TIMEOUT && uBytes != PIPE_ERROR)
            {
                //uBytes characters, without a null at the end.
            }
            uint uResult = Process.Close(&iExitCode);
        }

    What the process reads with GetPipeInput() is all there when it starts, or comes while it runs, from a ProcessInput. That also works for
        a process whose text does go to the screen: RunApplication(sPath, sArguments, &iExitCode, Input.Id()).

    It also gets the text of the applications that this one runs. When this process exits, so does the other one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Bytes for another process, which reads them while this one still writes. Create it, start the process with its Id(), and write.
class ProcessInput {
public:
	ProcessInput(void);
	~ProcessInput(void);	//Closes it.

	bool Create(uint uSize = 65536);	//Holds this many bytes that were not read yet. False without memory.
	//Waits while it is full. False if CTRL+C came, or if the processes that had it have ended.
	bool Write(const void *pIn, uint uBytes);
	void End(void);						//That was all: the process gets the rest, and then the end. It can also start after this.
	void Close(void);					//Nothing will be started with it any more. The process that has it still gets the rest.
	uint Id(void) const { return this->uId; }

private:
	ProcessInput(const ProcessInput &);
	ProcessInput &operator=(const ProcessInput &);

	uint uId;		//INPUT_NONE if there is none.
	bool bEnded;
};

class PipedProcess {
public:
	PipedProcess(void);
	~PipedProcess(void);	//Terminates the process if it still runs.

	//Returns PROCESS_EXITED if it started, like StartApplication(). It gets the input from GetPipeInput(), at most PIPE_MAX_INPUT bytes.
	uint Start(const char *sPath, const char *sArguments, const void *pInput = NULL, uint uInputBytes = 0);
	uint StartWithInput(const char *sPath, const char *sArguments, uint uInputId);	//Of a ProcessInput, or INPUT_OWN for that of this process.

	//The bytes read, 0 when the process exited and all was read, PIPE_TIMEOUT if the time was up or CTRL+C came, or PIPE_ERROR.
	uint Read(void *pOut, uint uBytes, uint uTimeout = WAIT_FOREVER);

	//How it ended, a PROCESSRESULT. PROCESS_RUNNING if it had not: then this ends it.
	uint Close(int *pExitCode = NULL);

	uint Id(void) const { return this->uId; }	//0 if there is none.

private:
	//Not copied: two objects would close the same application.
	PipedProcess(const PipedProcess &);
	PipedProcess &operator=(const PipedProcess &);

	uint uId;
};

//For the application that was started: takes the next bytes of its input, and waits until there are some. 0 at the end, if there is none, or
//	when CTRL+C came. An application also has the input of the one that runs it.
uint GetPipeInput(void *pOut, uint uBytes);
bool HasPipeInput(void);		//Is there one, also when it is at its end?
bool IsOutputPiped(void);		//The text of this process goes to another one or to a file. Then nobody sees questions, colors or progress.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
