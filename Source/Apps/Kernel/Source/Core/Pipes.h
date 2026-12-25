////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PIPES_H_
#define _PIPES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The text of a process that goes to the process that started it, instead of to the screen: SYS_PIPE_START. The pipe
        belongs to the console, so it also gets the text of processes that this one runs. What the kernel itself prints
        there, like why a process crashed, does not go into it.
    A process can also have an input: bytes that another process writes while this one reads them. It is given when the process starts, and goes
        on to the processes that this one runs. It has nothing to do with where its text goes.
    A process that prints more than fits waits until it is read.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PIPE_SIZE	16384	//Text that was not read yet.

typedef struct _tag_Pipe {
	uint uReaderId;			//The process that started the other one, 0 when it closed the pipe or ended.
	uint uWriterId;
	uint uWaiters;			//Threads in Read(): it is not freed until they are done.
	bool bEnded;			//The process exited. Nothing comes any more.
	uint uResult;			//PROCESSRESULT
	int iExitCode;
	WAITQUEUE Changed;
	uint uFirst;			//In Text, which starts again at its end.
	uint uCount;
	char cLast;				//The last character that was written.
	struct _tag_Pipe *pNext;
	char Text[PIPE_SIZE];
} PIPE;

typedef struct _tag_Input {
	uint uId;
	uint uOwnerId;			//The process that writes it, 0 once it is done or has ended.
	uint uReaders;			//Processes that have it.
	uint uWaiters;			//Threads that wait in Write or Read: it is not freed until they are done.
	bool bEnded;			//All was written. Without a reader yet, it waits for one.
	bool bUsed;				//It had a reader. When that is gone, writing makes no sense any more.
	WAITQUEUE Changed;
	uint uSize;				//Of Data.
	uint uFirst;			//In Data, which starts again at its end.
	uint uCount;
	struct _tag_Input *pNext;
	byte Data[];
} INPUT;

extern struct _tag_Mutex gPipesLock;

namespace Pipes {
	//Like StartApplication() in Loader.H.
	uint Start(const char *sPath, const char *sArguments, uint uInputId, uint *pId);
	uint Read(uint uId, void *pOut, uint uBytes, uint uTimeout);	//See SYS_PIPE_READ.
	uint Close(uint uId, int *pExitCode);							//See SYS_PIPE_CLOSE.

	//For the process at the other end:
	PIPE *Current(void);						//NULL if its text goes to the screen.
	void Write(PIPE *pPipe, const char *pText, uint uBytes);
	bool IsLineStart(PIPE *pPipe);				//What is written next is at the start of a line.
	uint GetInput(void *pOut, uint uBytes);		//See SYS_PIPE_GETINPUT.
	uint GetState(void);						//PIPESTATE_*

	//Inputs, see SYS_INPUT_CREATE. A process that was created gets one with Attach(), and gives it back with Detach().
	uint CreateInput(uint uSize);
	bool WriteInput(uint uId, const void *pIn, uint uBytes);
	void EndInput(uint uId);
	INPUT *Attach(uint uId);					//NULL for INPUT_NONE, or if there is no such input.
	void Detach(INPUT *pInput);

	void WriterEnded(PIPE *pPipe, uint uResult, int iExitCode);
	void CloseReader(uint uProcessId);			//It has ended: so do the processes that it reads from.
	void CloseInputs(uint uProcessId);			//It has ended: nothing more comes in the inputs that it wrote.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
