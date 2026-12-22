////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PIPES_H_
#define _PIPES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The text of a process that goes to the process that started it, instead of to the screen: SYS_PIPE_START. The pipe
        belongs to the console, so it also gets the text of processes that this one runs. What the kernel itself prints
        there, like why a process crashed, does not go into it.
    The process can also get input: all of it is there when it starts.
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
	byte *pInput;			//NULL for none.
	uint uInputBytes;
	uint uInputRead;
	struct _tag_Pipe *pNext;
	char Text[PIPE_SIZE];
} PIPE;

extern struct _tag_Mutex gPipesLock;

namespace Pipes {
	//Like StartApplication() in Loader.H.
	uint Start(const char *sPath, const char *sArguments, const void *pInput, uint uInputBytes, uint *pId);
	uint Read(uint uId, void *pOut, uint uBytes, uint uTimeout);	//See SYS_PIPE_READ.
	uint Close(uint uId, int *pExitCode);							//See SYS_PIPE_CLOSE.

	//For the process at the other end:
	PIPE *Current(void);						//NULL if its text goes to the screen.
	void Write(PIPE *pPipe, const char *pText, uint uBytes);
	uint GetInput(void *pOut, uint uBytes);

	void WriterEnded(PIPE *pPipe, uint uResult, int iExitCode);
	void CloseReader(uint uProcessId);			//It has ended: so do the processes that it reads from.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
