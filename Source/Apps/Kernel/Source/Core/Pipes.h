////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PIPES_H_
#define _PIPES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The text of a program that goes to the program that started it, instead of to the screen: SYS_PIPE_START. The pipe
        belongs to the console, so it also gets the text of programs that this one runs. What the kernel itself prints
        there, like why a program crashed, does not go into it.
    The program can also get input: all of it is there when it starts.
    A program that prints more than fits waits until it is read.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PIPE_SIZE	16384	//Text that was not read yet.

typedef struct _tag_Pipe {
	uint uReaderId;			//The program that started the other one, 0 when it closed the pipe or ended.
	uint uWriterId;
	uint uWaiters;			//Threads in Read(): it is not freed until they are done.
	bool bEnded;			//The program ended. Nothing comes any more.
	uint uResult;			//PROGRAMRESULT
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

namespace Pipes {
	//Like StartProgram() in Loader.H.
	uint Start(const char *sPath, const char *sArguments, const void *pInput, uint uInputBytes, uint *pId);
	uint Read(uint uId, void *pOut, uint uBytes, uint uTimeout);	//See SYS_PIPE_READ.
	uint Close(uint uId, int *pExitCode);							//See SYS_PIPE_CLOSE.

	//For the program at the other end:
	PIPE *Current(void);						//NULL if its text goes to the screen.
	void Write(PIPE *pPipe, const char *pText, uint uBytes);
	uint GetInput(void *pOut, uint uBytes);

	void WriterEnded(PIPE *pPipe, uint uResult, int iExitCode);
	void CloseReader(uint uProgramId);			//It has ended: so do the programs that it reads from.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
