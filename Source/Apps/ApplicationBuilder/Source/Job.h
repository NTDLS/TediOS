////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _JOB_H_
#define _JOB_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    One run of a compiler, assembler or linker, and running many of them on all CPUs.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Strings.h"

class Job {
public:
	Job(void) : uStartTime(0) { }
	String CommandLine(void) const { return this->Executable + " " + this->Arguments; }

	String Name;		//For messages: the source, or the application.
	String Executable;
	//As on Windows: a word in double quotes can have spaces, and \" is a quote. So the same Library.txt works on both.
	String Arguments;
	String Directory;	//Where it runs.
	String Output;		//The file that it makes.
	ui64 uStartTime;	//See Files::CurrentTime().

	//Runs jobs at the same time. After one fails no others start, and the build ends when those that run have ended.
	static void RunAll(const List<Job *> &Jobs, void (*pWhenDone)(const Job *pJob) = NULL);
	bool Run(String *pText);	//Only this one. False if it failed. pText gets what it said, without the line breaks at the end.
};

//Calls pDo with each number below uCount, on all CPUs at once, or on uMost of them. Returns when all are done.
void RunParallel(uint uCount, void (*pDo)(void *pContext, uint uIndex), void *pContext, uint uMost = 0);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
