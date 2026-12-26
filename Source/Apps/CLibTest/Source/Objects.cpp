////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    C++ in an application with newlib: global objects with a constructor, and threads, which come from TediOS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Newlib/Platform.h"
#include <stdio.h>
#include "Tests.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define THREADS		8
#define LINES		300

class Counted {
public:
	Counted(int iValue);

	int iValue;
	static int iCreated;
};

int Counted::iCreated;

Counted::Counted(int iValue)
{
	iCreated++;
	this->iValue = iValue * 2;
}

static Counted gFirst(5);
static Counted gSecond(gFirst.iValue);

//These two are made before all others, the one with the lowest number first.
class Early {
public:
	Early(int iNumber);
};

static int giEarlyOrder;

Early::Early(int iNumber)
{
	giEarlyOrder = (Counted::iCreated == 0) ? giEarlyOrder * 10 + iNumber : -1;
}

static Early gSecondEarly __attribute__((init_priority(2000))) (2);
static Early gFirstEarly __attribute__((init_priority(1000))) (1);

void TestObjects(void)
{
	CHECK(Counted::iCreated == 2 && gFirst.iValue == 10 && gSecond.iValue == 20);
	CHECK(giEarlyOrder == 12);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct THREADTEST {
	FILE *pFile;
	int iNumber;
	bool bGood;
};

static __thread int giMine = 5; //Alone on purpose: with so few bytes, the linker does not round their size up.

//Each thread has an errno, a strtok() and a giMine of its own, and all write lines to the same file.
static int RunThread(void *pParameter)
{
	THREADTEST *pTest = (THREADTEST *)pParameter;
	bool bGood = giMine == 5;
	giMine += pTest->iNumber;
	errno = pTest->iNumber;
	for(int iLine = 0; iLine < LINES; iLine++)
	{
		char sText[64];
		sprintf(sText, "%d a%d b%d", pTest->iNumber, iLine, iLine * 2);
		bGood &= atoi(strtok(sText, " ")) == pTest->iNumber;
		if(iLine % 10 == 0)
		{
			usleep(1000);
		}
		bGood &= atoi(strtok(NULL, " ") + 1) == iLine && atoi(strtok(NULL, " ") + 1) == iLine * 2;
		fprintf(pTest->pFile, "%d %d %s\n", pTest->iNumber, iLine, "the end");
		void *p = malloc(iLine * 13 + 1);
		bGood &= p != NULL;
		free(p);
	}
	pTest->bGood = bGood && errno == pTest->iNumber && giMine == 5 + pTest->iNumber;
	return 0;
}

void TestThreads(void)
{
	THREADTEST Tests[THREADS];
	uint uIds[THREADS];
	int iNext[THREADS] = { 0 };
	const char *sPath = "/tmp/threads.txt";
	FILE *pFile = fopen(sPath, "w+");
	CHECK(pFile != NULL);
	if(!pFile)
	{
		return;
	}
	errno = 99;
	for(int iThread = 0; iThread < THREADS; iThread++)
	{
		Tests[iThread].pFile = pFile;
		Tests[iThread].iNumber = iThread + 1;
		Tests[iThread].bGood = false;
		if(!CreateThread(RunThread, &Tests[iThread], &uIds[iThread]))
		{
			uIds[iThread] = 0;
		}
	}
	const int iError = errno;
	for(int iThread = 0; iThread < THREADS; iThread++)
	{
		CHECK(uIds[iThread] && WaitThread(uIds[iThread], WAIT_FOREVER, NULL) == PROCESS_EXITED);
		CHECK(Tests[iThread].bGood);
	}
	CHECK(iError == 99 && giMine == 5);

	//Every line is whole, and those of one thread are in order.
	rewind(pFile);
	int iNumber;
	int iLine;
	int iLines = 0;
	bool bGood = true;
	while(fscanf(pFile, "%d %d the end\n", &iNumber, &iLine) == 2)
	{
		bGood &= iNumber >= 1 && iNumber <= THREADS && iNext[iNumber - 1]++ == iLine;
		iLines++;
	}
	CHECK(bGood && iLines == THREADS * LINES);
	fclose(pFile);
	unlink(sPath);
}
