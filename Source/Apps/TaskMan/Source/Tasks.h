////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TASKMAN_TASKS_H_
#define _TASKMAN_TASKS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tasks: the running processes, with the part of the CPUs that each one uses, and how busy every CPU is. Update() measures from
        the last call to this one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TASKS_MAX			128
#define TASKS_MAX_CPUS		32

//Also the columns of the list, in this order.
#define TASKFIELD_NAME		0
#define TASKFIELD_APPLICATION	1
#define TASKFIELD_ID		2
#define TASKFIELD_STATE		3
#define TASKFIELD_CPU		4
#define TASKFIELD_TIME		5
#define TASKFIELD_THREADS	6
#define TASKFIELD_MEMORY	7
#define TASKFIELD_COUNT		8

typedef struct _tag_Task {
	PROCESSINFO Info;
	uint uWindow;					//The one to bring to the front, 0 if it has none.
	char sTitle[WINDOW_TITLE_SIZE];	//Of that window.
	int iCpu;						//Thousandths of all CPUs together, since the last time.
	bool bSystem;					//The desktop and what started it: TediOS needs them.
} TASK;

class Tasks {
public:
	Tasks(void);

	void Update(void);
	void Sort(int iField, bool bDown);	//TASKFIELD_*

	int Count(void) const { return this->iCount; }
	const TASK *Get(int iTask) const { return &this->List[iTask]; }
	const TASK *Find(uint uId) const;	//NULL if it is gone.
	static const char *FileName(const TASK *pTask);	//Without the directories.

	int Cpus(void) const { return this->iCpus; }
	int CpuLoad(int iCpu) const { return this->iLoads[iCpu]; }	//Thousandths.
	int Load(void) const;				//Of all of them.
	ui64 MemoryUsed(void) const { return this->Memory.Status.uBytesUsed; }
	ui64 MemoryTotal(void) const { return this->Memory.Status.uBytesTotal; }

	static bool BringToFront(const TASK *pTask);
	static bool End(const TASK *pTask);

private:
	void UpdateCpus(void);
	void FindWindows(void);
	static int Compare(const TASK *pA, const TASK *pB, int iField);

	TASK List[TASKS_MAX];
	int iCount;
	uint uLastTimes[TASKS_MAX][2];		//The id and the CPU time of each application the last time.
	int iLastCount;
	uint uLastTick;

	SYSCPUINFO LastCpus[TASKS_MAX_CPUS];
	int iLoads[TASKS_MAX_CPUS];
	int iCpus;
	SYSMEMORYINFO Memory;
	PROCESSINFO Processes[TASKS_MAX];	//What the kernel filled in. Too large for the stack.
	SYSWINDOWINFO Windows[TASKS_MAX];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
