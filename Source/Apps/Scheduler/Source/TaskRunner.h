////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_TASKRUNNER_H_
#define _SCHEDULER_TASKRUNNER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Runs the applications of the tasks, each on a console of its own, and writes what happens on the screen and in
        AppData\Scheduler\Log.txt. A thread for each process waits until it exits: the kernel only tells the exit code
        to a process that already waits for it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Tasks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_RUNS		32		//Applications at the same time.

class TaskRunner {

public:
	TaskRunner(void);

	void SetLog(bool bLog) { this->bLog = bLog; }
	void Write(const char *sText);			//A line with the time in front.

	//False if it could not be started now, but has to be tried again: it has windows, and there is no desktop yet.
	bool Run(const TASK *pTask);
	void Collect(void);						//Frees what the processes that exited used.
	uint Running(void);						//How many processes run.

private:
	TaskRunner(const TaskRunner &);
	TaskRunner &operator=(const TaskRunner &);

	enum STATE { STATE_FREE, STATE_RUNNING, STATE_DONE };

	struct RUN {
		TaskRunner *pRunner;
		volatile STATE State;
		char sName[TASK_NAME_SIZE];
		char sPath[APPLICATION_MAX_PATH];
		char *sArguments;					//Allocated, while State is STATE_RUNNING.
		char sDirectory[APPLICATION_MAX_PATH];
		uint uTimeout;
		uint uThread;
		volatile uint uProcess;				//0 until it was started.
	};

	static int RunThread(void *pArgument);
	void RunAndWait(RUN *pRun);

	bool bLog;
	char sLogPath[APPLICATION_MAX_PATH];
	char sStartDirectory[APPLICATION_MAX_PATH];
	Mutex LogLock;
	Mutex DirectoryLock;					//An application starts in the current directory, all threads have the same one.
	RUN *pRuns;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
