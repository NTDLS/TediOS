////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _JOB_CPP_
#define _JOB_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Job.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "Files.h"
#include "Job.h"

#define WORKER_STACK	(256 * 1024)
#define MAX_WORKERS		64

static Mutex ScreenMutex;		//The messages of two do not mix.
static Mutex DirectoryMutex;	//A process starts in the current directory of this one, which all threads share.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Parallel_Work {
	volatile uint uNext;
	uint uCount;
	void (*pDo)(void *pContext, uint uIndex);
	void *pContext;
} PARALLELWORK;

static int Worker(void *pArgument)
{
	PARALLELWORK *pWork = (PARALLELWORK *)pArgument;
	for(uint uIndex = AtomicAdd(&pWork->uNext, 1); uIndex < pWork->uCount; uIndex = AtomicAdd(&pWork->uNext, 1))
	{
		pWork->pDo(pWork->pContext, uIndex);
	}
	return 0;
}

void RunParallel(uint uCount, void (*pDo)(void *pContext, uint uIndex), void *pContext, uint uMost)
{
	PARALLELWORK Work = { 0, uCount, pDo, pContext };
	uint uWorkers = GetCpuCount();
	uWorkers = (uMost && uWorkers > uMost) ? uMost : uWorkers;
	uWorkers = (uWorkers > MAX_WORKERS) ? MAX_WORKERS : uWorkers;
	uWorkers = (uWorkers > uCount) ? uCount : uWorkers;
	uint Ids[MAX_WORKERS];
	uint uStarted = 0;
	while(uStarted + 1 < uWorkers && CreateThread(Worker, &Work, &Ids[uStarted], WORKER_STACK))
	{
		uStarted++;
	}
	(void)Worker(&Work); //This thread is the last one.
	for(uint uThread = 0; uThread < uStarted; uThread++)
	{
		while(WaitThread(Ids[uThread], WAIT_FOREVER, NULL) == PROCESS_RUNNING)
		{
			FailBuild("Canceled.");
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Jobs_Work {
	const List<Job *> *pJobs;
	void (*pWhenDone)(const Job *pJob);
	volatile uint uFailed;
	Mutex FailedMutex;
	String Failed;	//Their names.
} JOBSWORK;

void Job::RunAll(const List<Job *> &Jobs, void (*pWhenDone)(const Job *pJob))
{
	struct Local {
		static void Do(void *pContext, uint uIndex)
		{
			JOBSWORK *pWork = (JOBSWORK *)pContext;
			Job *pJob = (*pWork->pJobs)[uIndex];
			if(pWork->uFailed)
			{
				return;
			}
			String Text;
			const bool bOK = pJob->Run(&Text);
			if(!Text.IsEmpty())
			{
				ScreenMutex.Lock();
				printf("%s\n", Text.Text());
				ScreenMutex.Unlock();
			}
			if(bOK)
			{
				if(pWork->pWhenDone)
				{
					pWork->pWhenDone(pJob);
				}
				return;
			}
			pWork->FailedMutex.Lock();
			pWork->Failed += pWork->uFailed ? ", " : "";
			pWork->Failed += pJob->Name;
			pWork->uFailed = 1;
			pWork->FailedMutex.Unlock();
		}
	};

	JOBSWORK Work;
	memset(&Work.FailedMutex, 0, sizeof(Work.FailedMutex));
	Work.pJobs = &Jobs;
	Work.pWhenDone = pWhenDone;
	Work.uFailed = 0;
	RunParallel(Jobs.Count(), Local::Do, &Work);
	if(Work.uFailed)
	{
		FailBuild("Failed: %s", Work.Failed.Text());
	}
}

//The arguments of Windows, as TediOS has them: "" is a quote in a word with quotes, and a \ is only a \.
static char *ConvertArguments(const String &Arguments)
{
	List<String> Words;
	const char *sNext = Arguments.Text();
	for(;;)
	{
		while(*sNext == ' ')
		{
			sNext++;
		}
		if(!*sNext)
		{
			break;
		}
		String Word;
		bool bQuoted = false;
		for(; *sNext && (bQuoted || *sNext != ' '); sNext++)
		{
			if(sNext[0] == '\\' && sNext[1] == '"')
			{
				Word += *++sNext;
			}
			else if(*sNext == '"')
			{
				bQuoted = !bQuoted;
			}
			else{
				Word += *sNext;
			}
		}
		Words.Add(Word);
	}

	const char **psWords = new const char *[Words.Count() + 1];
	for(uint uWord = 0; uWord < Words.Count(); uWord++)
	{
		psWords[uWord] = Words[uWord].Text();
	}
	char *sResult = JoinArguments(Words.Count(), psWords);
	delete[] psWords;
	if(!sResult)
	{
		FailBuild("There is not enough memory.");
	}
	return sResult;
}

bool Job::Run(String *pText)
{
	char *sArguments = ConvertArguments(this->Arguments);
	PipedProcess Process;
	this->uStartTime = Files::CurrentTime();
	DirectoryMutex.Lock();
	const bool bDirectory = SetCurrentDirectory(this->Directory.Text());
	const uint uStarted = bDirectory ? Process.Start(this->Executable.Text(), sArguments) : (uint)PROCESS_NOT_FOUND;
	DirectoryMutex.Unlock();
	free(sArguments);
	if(!bDirectory)
	{
		FailBuild("There is no directory %s", this->Directory.Text());
	}
	if(uStarted != PROCESS_EXITED)
	{
		FailBuild("%s %s", this->Executable.Text(), StartErrorText(uStarted));
	}

	String Text;
	char sPart[4096];
	uint uBytes;
	while((uBytes = Process.Read(sPart, sizeof(sPart))) != 0)
	{
		if(uBytes == PIPE_TIMEOUT || uBytes == PIPE_ERROR)
		{
			FailBuild("Canceled.");
		}
		Text += String(sPart, uBytes);
	}
	int iExitCode = 1;
	const uint uResult = Process.Close(&iExitCode);
	uint uLength = Text.Length();
	while(uLength && IsWhiteSpace(Text.Text()[uLength - 1]))
	{
		uLength--;
	}
	*pText = Text.Start(uLength);
	return uResult == PROCESS_EXITED && iExitCode == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
