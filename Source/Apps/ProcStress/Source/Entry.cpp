////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PROCSTRESS_ENTRY_CPP_
#define _PROCSTRESS_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Starts and ends processes in every way there is, from many threads at once, and checks what comes back:
        ProcStress [seconds] [threads] [nowindows]      20 seconds and 8 threads if they are not given.
    It covers running, starting, arguments, killing and crashing processes, pipes, hosted consoles, CTRL+C, threads, the environment and the current
        directory, and on a desktop also windows, unless there is "nowindows": those take the keys, also CTRL+C. At the end, no process and no memory may be left over.
    The processes it starts are itself, with "child" and what to do as the arguments.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFAULT_SECONDS		20
#define DEFAULT_THREADS		8
#define MAX_THREADS			32
#define MAX_TIME			20000	//Milliseconds that anything may take before it counts as lost.
#define CTRLC_EXIT_CODE		77
#define MAX_LISTED			256
#define PIPE_LINES			400
#define MAX_WORDS			10		//In the arguments of a process.
#define OWN_HEAP			(16 * 1024 * 1024)
#define MAX_LEAK			(256 * 1024) //Of the memory of the system: other processes and the network also use some.

typedef struct _tag_Test {
	const char *sName;
	bool (*pRun)(uint uRandom);
	volatile uint uCount;
	volatile uint uTime;		//Milliseconds.
} TEST;

static volatile uint gFailed;
static volatile bool gStop;
static bool gNoWindows;
static char gPath[APPLICATION_MAX_PATH];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Fail(const char *sWhat, uint uExpected, uint uGot)
{
	if(Keyboard::KillCommand())
	{
		return false; //CTRL+C ends the waits of this process too, and then nothing is as expected.
	}
	(void)AtomicAdd(&gFailed, 1);
	printf("FAIL %s: %u expected, got %u\n", sWhat, uExpected, uGot);
	return false;
}

static uint Random(uint *pSeed)
{
	*pSeed = *pSeed * 1664525u + 1013904223u;
	return *pSeed >> 8;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The processes that are started:

static volatile uint gShared;
static char *gText;
static volatile bool gReady;

static int ChildThread(void *pArgument)
{
	(void)AtomicAdd(&gShared, 1);
	(void)Sleep((uint)(uintptr_t)pArgument);
	return (int)(uintptr_t)pArgument;
}

//Takes the null off the end of the text all the time, while the kernel reads it.
static int TextThread(void *pArgument)
{
	const uint uLength = (uint)(uintptr_t)pArgument;
	while(!gReady)
	{
		YieldThread();
	}
	for(;;)
	{
		gText[uLength] = 'x';
		gText[uLength] = '\0';
	}
	return 0;
}

//Has threads in every kind of wait when it is killed.
static int BusyThread(void *pArgument)
{
	for(uint uRound = (uint)(uintptr_t)pArgument;; uRound++)
	{
		switch(uRound % 4)
		{
			case 0:
				(void)Sleep(1);
				break;
			case 1:
				printf("%u\n", uRound);
				break;
			case 2:
				free(malloc(4096 + uRound % 65536));
				break;
			default:
				(void)SetEnv("BUSY", (uRound & 4) ? "1" : "22");
				break;
		}
	}
	return 0;
}

static int WindowThread(void *pArgument)
{
	Window *pWindow = (Window *)pArgument;
	while(pWindow->IsOpen())
	{
		//The pixels can go away at any time: this process may crash, and nothing else.
		GetRandomBytes(pWindow->Pixels(), 60 * 60 * sizeof(uint));
	}
	return 0;
}

//One of the words that TestArguments() gives to a process. Both sides make it from the same seed. It has spaces and quotes, and can be empty.
static char *MakeWord(uint *pSeed)
{
	static const char sLetters[] = "ab \"\\\t%|>/x";
	const uint uKind = Random(pSeed) % 16;
	const uint uLength = Random(pSeed) % (uKind == 0 ? 60000 : uKind < 4 ? 1200 : 12);
	char *sWord = (char *)malloc(uLength + 1);
	for(uint uChar = 0; sWord && uChar <= uLength; uChar++)
	{
		sWord[uChar] = (uChar < uLength) ? sLetters[Random(pSeed) % (sizeof(sLetters) - 1)] : '\0';
	}
	return sWord;
}

//Checks its arguments: a seed, and then MAX_WORDS words. Returns 0, or the number of the first wrong one.
static int CheckWords(uint uSeed, const char *sArguments)
{
	for(uint uWord = 1; uWord <= MAX_WORDS; uWord++)
	{
		char *sExpected = MakeWord(&uSeed);
		char *sGot = TakeArgument(&sArguments);
		const bool bSame = sExpected && sGot && strcmp(sExpected, sGot) == 0;
		free(sExpected);
		free(sGot);
		if(!bSame)
		{
			return (int)uWord;
		}
	}
	return *sArguments ? (int)MAX_WORDS + 1 : 0;
}

static int Child(const char *sArguments)
{
	char sWhat[32], sNumber[32];
	uint uId;
	(void)NextArgument(&sArguments, sWhat, sizeof(sWhat));
	const uint uNumber = NextArgument(&sArguments, sNumber, sizeof(sNumber)) ? (uint)atoi(sNumber) : 0;

	if(!strcmp(sWhat, "words"))
	{
		return CheckWords(uNumber, sArguments);
	}
	if(!strcmp(sWhat, "exit"))
	{
		return (int)uNumber;
	}
	if(!strcmp(sWhat, "print"))
	{
		for(uint uLine = 0; uLine < uNumber; uLine++)
		{
			printf("Line %08u of the process.\n", uLine);
		}
		return (int)uNumber;
	}
	if(!strcmp(sWhat, "input")) //Checks its input, or only the first uNumber bytes, and returns what is left of the count.
	{
		byte Part[1000];
		uint uDone = 0;
		uint uGot;
		while((!uNumber || uDone < uNumber) && (uGot = GetPipeInput(Part, 1 + uDone % sizeof(Part))) != 0)
		{
			for(uint uByte = 0; uByte < uGot; uByte++, uDone++)
			{
				if(Part[uByte] != (byte)(uDone * 7 + uDone / 256))
				{
					return -1;
				}
			}
		}
		return (int)(uDone % 100000);
	}
	if(!strcmp(sWhat, "inherit")) //The application that this one runs reads the input.
	{
		int iExitCode = -2;
		(void)RunApplication(gPath, "child input", &iExitCode);
		return iExitCode;
	}
	if(!strcmp(sWhat, "sleep")) //Until CTRL+C.
	{
		printf("ready\n");
		while(!Keyboard::KillCommand())
		{
			(void)Sleep(MAX_TIME * 2);
		}
		return CTRLC_EXIT_CODE;
	}
	if(!strcmp(sWhat, "keys")) //Prints keys until Z.
	{
		printf("ready\n");
		KEYPRESS Key;
		do {
			Keyboard::GetKey(&Key);
			printf("%c", Key.cCharacter);
		} while(Key.cCharacter != 'Z');
		return 5;
	}
	if(!strcmp(sWhat, "tree")) //Runs itself, deeper each time.
	{
		char sNext[64];
		snprintf(sNext, sizeof(sNext), uNumber ? "child tree %u" : "child busy", uNumber - 1);
		return (int)RunApplication(gPath, sNext);
	}
	if(!strcmp(sWhat, "busy"))
	{
		for(uint uThread = 0; uThread < 5; uThread++)
		{
			(void)CreateThread(BusyThread, (void *)(uintptr_t)uThread, &uId);
		}
		(void)Sleep(uNumber ? uNumber : WAIT_FOREVER);
		return 6; //The other threads still run.
	}
	if(!strcmp(sWhat, "crash"))
	{
		static char Large[100000];
		memset(Large, 'x', sizeof(Large) - 1);
		switch(uNumber % 6)
		{
			case 0:
				*(volatile uint *)16 = 1;
				break;
			case 1:
				Console::PutS((const char *)0x1000);
				break;
			case 2:
				GetRandomBytes((void *)(PROCESS_HEAP_LIMIT - 4096), 64);
				break;
			case 3: //The kernel has a copy of the arguments, and then the path is not there.
				(void)RunApplication((const char *)0x1000, Large);
				break;
			case 4: //Arguments that end where the memory ends.
				(void)RunApplication(gPath, (const char *)0x1000);
				break;
			default:
				Abort("This is a test");
				break;
		}
		return 0;
	}
	if(!strcmp(sWhat, "text")) //A text at the very end of the heap, so without its null the kernel gets to where there is no memory.
	{
		const uint uLength = 63;
		if(!CreateThread(TextThread, (void *)(uintptr_t)uLength, &uId))
		{
			return 1;
		}
		gText = (char *)SysCall(SYS_MEM_GROWHEAP, 1) + 4096 - (uLength + 1);
		memset(gText, '-', uLength);
		gReady = true;
		for(uint uRound = 0; uRound < 2000; uRound++)
		{
			Console::PutS(gText);
			(void)SetEnv("TEXT", gText);
			(void)SetCurrentDirectory(gText);
		}
		return 0;
	}
	if(!strcmp(sWhat, "window"))
	{
		Window Test;
		if(!Test.Create(uNumber % 300, uNumber % 200, 120, 100, "ProcStress"))
		{
			return 1;
		}
		(void)Test.SetState(WINDOWSTATE_NORMAL);
		const bool bThread = uNumber % 2;
		if(bThread)
		{
			(void)CreateThread(WindowThread, &Test, &uId);
		}
		for(uint uRound = 0; uRound < 20; uRound++)
		{
			(void)Test.SetBounds((uNumber + uRound * 7) % 300, (uNumber + uRound * 5) % 200, 100 + uRound * 3 % 50, 80 + uRound);
			(void)Test.Draw(0, 0, Test.Width(), Test.Height());
			(void)Test.SetTitle(uRound % 2 ? "ProcStress" : "ProcStress *");
			WINDOWEVENT Event;
			(void)Desktop::WaitEvent(&Event, 1);
		}
		return 0; //Exit() closes the window, with the other thread still at it.
	}
	return 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The tests. Each returns false after Fail().

static bool TestRun(uint uRandom)
{
	char sArguments[64];
	int iExitCode = -1;
	snprintf(sArguments, sizeof(sArguments), "child exit %u", uRandom % 1000);
	const uint uResult = RunApplication(gPath, sArguments, &iExitCode);
	if(uResult != PROCESS_EXITED)
	{
		return Fail("run, result", PROCESS_EXITED, uResult);
	}
	return iExitCode == (int)(uRandom % 1000) || Fail("run, exit code", uRandom % 1000, (uint)iExitCode);
}

static bool TestArguments(uint uRandom)
{
	char sSeed[16];
	char *psWords[3 + MAX_WORDS] = { (char *)"child", (char *)"words", sSeed };
	uint uSeed = uRandom & 0x7FFFFFFF;
	uint uResult = PROCESS_NO_MEMORY;
	int iExitCode = -1;
	bool bMemory = true;
	snprintf(sSeed, sizeof(sSeed), "%u", uSeed);
	for(uint uWord = 0; uWord < MAX_WORDS; uWord++)
	{
		psWords[3 + uWord] = MakeWord(&uSeed);
		bMemory = bMemory && psWords[3 + uWord];
	}
	char *sArguments = bMemory ? JoinArguments(3 + MAX_WORDS, psWords) : NULL;
	if(sArguments)
	{
		uResult = RunApplication(gPath, sArguments, &iExitCode);
	}
	free(sArguments);
	for(uint uWord = 0; uWord < MAX_WORDS; uWord++)
	{
		free(psWords[3 + uWord]);
	}
	if(uResult != PROCESS_EXITED)
	{
		return Fail("arguments, result", PROCESS_EXITED, uResult);
	}
	return iExitCode == 0 || Fail("arguments, wrong word", 0, (uint)iExitCode);
}

static bool TestCrash(uint uRandom)
{
	char sArguments[64];
	snprintf(sArguments, sizeof(sArguments), "child crash %u", uRandom);
	PipedProcess Process;
	uint uResult = Process.Start(gPath, sArguments);
	if(uResult != PROCESS_EXITED)
	{
		return Fail("crash, start", PROCESS_EXITED, uResult);
	}
	char sText[256];
	while((uResult = Process.Read(sText, sizeof(sText), MAX_TIME)) != 0)
	{
		if(uResult == PIPE_TIMEOUT || uResult == PIPE_ERROR)
		{
			return Fail("crash, read", 0, uResult);
		}
	}
	uResult = Process.Close();
	return uResult == PROCESS_CRASHED || Fail("crash, result", PROCESS_CRASHED, uResult);
}

static bool TestPipe(uint uRandom)
{
	const uint uLines = uRandom % PIPE_LINES;
	char sArguments[64];
	snprintf(sArguments, sizeof(sArguments), "child print %u", uLines);
	PipedProcess Process;
	uint uResult = Process.Start(gPath, sArguments);
	if(uResult != PROCESS_EXITED)
	{
		return Fail("pipe, start", PROCESS_EXITED, uResult);
	}
	char sLine[64], sExpected[64], sText[512];
	uint uLine = 0, uLength = 0;
	while((uResult = Process.Read(sText, 1 + uRandom % sizeof(sText), MAX_TIME)) != 0)
	{
		if(uResult == PIPE_TIMEOUT || uResult == PIPE_ERROR)
		{
			return Fail("pipe, read", 0, uResult);
		}
		for(uint uChar = 0; uChar < uResult; uChar++)
		{
			if(sText[uChar] != '\n')
			{
				sLine[uLength++ % sizeof(sLine)] = sText[uChar];
				continue;
			}
			sLine[uLength % sizeof(sLine)] = '\0';
			uLength = 0;
			snprintf(sExpected, sizeof(sExpected), "Line %08u of the process.", uLine);
			if(strcmp(sLine, sExpected))
			{
				printf("\"%s\" instead of \"%s\"\n", sLine, sExpected);
				return Fail("pipe, line", uLine, uLine);
			}
			uLine++;
		}
	}
	int iExitCode = -1;
	uResult = Process.Close(&iExitCode);
	if(uResult != PROCESS_EXITED || iExitCode != (int)uLines)
	{
		return Fail("pipe, exit code", uLines, uResult ? uResult : (uint)iExitCode);
	}
	return uLine == uLines || Fail("pipe, lines", uLines, uLine);
}

//Writes to a process while it reads, in a buffer that is much smaller. Every fourth one stops in the middle.
static bool TestInput(uint uRandom)
{
	const uint uBytes = uRandom % 200000;
	const bool bPart = uRandom % 4 == 0;
	char sArguments[64];
	snprintf(sArguments, sizeof(sArguments), (uRandom % 4 == 1) ? "child inherit" : "child input %u", bPart ? 1 + uBytes / 2 : 0);
	ProcessInput Input;
	PipedProcess Process;
	if(!Input.Create(1 + uRandom % 9000))
	{
		return Fail("input, create", 1, 0);
	}
	uint uResult = Process.StartWithInput(gPath, sArguments, Input.Id());
	if(uResult != PROCESS_EXITED)
	{
		return Fail("input, start", PROCESS_EXITED, uResult);
	}
	byte Part[777];
	uint uDone = 0;
	while(uDone < uBytes)
	{
		uint uPart = 0;
		for(; uPart < sizeof(Part) && uDone < uBytes; uPart++, uDone++)
		{
			Part[uPart] = (byte)(uDone * 7 + uDone / 256);
		}
		if(!Input.Write(Part, uPart))
		{
			if(!bPart)
			{
				return Fail("input, write", 1, 0);
			}
			break;
		}
	}
	Input.End();
	char sText[64];
	uResult = Process.Read(sText, sizeof(sText), MAX_TIME);
	if(uResult)
	{
		return Fail("input, read", 0, uResult);
	}
	int iExitCode = -1;
	uResult = Process.Close(&iExitCode);
	if(uResult != PROCESS_EXITED || iExitCode < 0 || (!bPart && iExitCode != (int)(uBytes % 100000)))
	{
		return Fail("input, exit code", uBytes % 100000, uResult ? uResult : (uint)iExitCode);
	}
	return true;
}

//Copies to the clipboard while others do that too: what comes back must be one of these texts, and not a mix.
static bool TestClipboard(uint uRandom)
{
	const uint uSize = 1 + uRandom % 5000;
	char *pText = (char *)malloc(uSize);
	memset(pText, 'a' + uSize % 26, uSize);
	const bool bSet = Clipboard::SetText(pText, uSize);
	free(pText);
	uint uLength;
	pText = Clipboard::GetText(&uLength);
	if(!bSet || !pText)
	{
		return Fail("clipboard", 1, 0);
	}
	bool bGood = uLength <= 5000;
	for(uint uChar = 0; uChar < uLength && bGood; uChar++)
	{
		bGood = pText[uChar] == (char)('a' + uLength % 26);
	}
	free(pText);
	return bGood || Fail("clipboard, text", uSize, uLength);
}

//Closes the pipe in the middle: of the text, or of a tree of processes.
static bool TestPipeClose(uint uRandom)
{
	PipedProcess Process;
	const uint uResult = Process.Start(gPath, (uRandom & 1) ? "child print 1000000" : "child tree 2");
	if(uResult != PROCESS_EXITED)
	{
		return Fail("close, start", PROCESS_EXITED, uResult);
	}
	char sText[64];
	(void)Process.Read(sText, sizeof(sText), uRandom % 50);
	const uint uClosed = Process.Close();
	return uClosed == PROCESS_RUNNING || Fail("close, result", PROCESS_RUNNING, uClosed);
}

//Waits until a process has ended.
static bool WaitUntilGone(const char *sWhat, uint uId)
{
	int iExitCode;
	const uint uStart = GetTickCount();
	while(WaitProcess(uId, 1000, &iExitCode) == PROCESS_RUNNING)
	{
		if(GetTickCount() - uStart > MAX_TIME)
		{
			return Fail(sWhat, PROCESS_NOT_FOUND, PROCESS_RUNNING);
		}
	}
	return true;
}

static bool TestKill(uint uRandom)
{
	uint uId;
	const uint uResult = StartApplication(gPath, (uRandom & 1) ? "child tree 3" : "child busy", &uId);
	if(uResult != PROCESS_EXITED)
	{
		return Fail("kill, start", PROCESS_EXITED, uResult);
	}
	(void)Sleep(uRandom % 60); //Often before it is loaded.
	if(!KillProcess(uId))
	{
		return Fail("kill", 1, 0);
	}
	return WaitUntilGone("kill, wait", uId);
}

//Exits with threads that still run.
static bool TestThreadsLeft(uint uRandom)
{
	int iExitCode = -1;
	char sArguments[64];
	snprintf(sArguments, sizeof(sArguments), "child busy %u", 1 + uRandom % 20);
	PipedProcess Process;
	uint uResult = Process.Start(gPath, sArguments);
	if(uResult != PROCESS_EXITED)
	{
		return Fail("threads left, start", PROCESS_EXITED, uResult);
	}
	char sText[512];
	while((uResult = Process.Read(sText, sizeof(sText), MAX_TIME)) != 0)
	{
		if(uResult == PIPE_TIMEOUT || uResult == PIPE_ERROR)
		{
			return Fail("threads left, read", 0, uResult);
		}
	}
	uResult = Process.Close(&iExitCode);
	return (uResult == PROCESS_EXITED && iExitCode == 6) || Fail("threads left, exit code", 6, uResult ? uResult : (uint)iExitCode);
}

//Waits until the process on a console has ended. Returns false after Fail().
static bool WaitForConsole(const char *sWhat, uint uId, SYSCONSOLEINFO *pInfo)
{
	const uint uStart = GetTickCount();
	while(HostedConsole::GetInfo(uId, pInfo) && pInfo->uResult == PROCESS_RUNNING)
	{
		if(GetTickCount() - uStart > MAX_TIME)
		{
			(void)KillProcess(uId);
			return Fail(sWhat, PROCESS_EXITED, PROCESS_RUNNING);
		}
		(void)HostedConsole::WaitForChange(uId, 1000);
	}
	return true;
}

static bool IsReady(uint uId)
{
	SYSCONSOLEINFO Info;
	const uint uStart = GetTickCount();
	ushort Cells[132];
	while(GetTickCount() - uStart < MAX_TIME)
	{
		if(!HostedConsole::GetInfo(uId, &Info))
		{
			return false;
		}
		if(HostedConsole::ReadLines(uId, 0, 1, Cells) && (Cells[0] & 0xFF) == 'r')
		{
			return true;
		}
		(void)HostedConsole::WaitForChange(uId, 1000);
	}
	return false;
}

//CTRL+C must end every wait, also one that is about to start.
static bool TestBreak(uint uRandom)
{
	const SYSCONSOLESTART Options = { 80, 25, true };
	uint uId;
	uint uResult = HostedConsole::Start(gPath, "child sleep", &uId, &Options);
	if(uResult != PROCESS_EXITED)
	{
		return Fail("break, start", PROCESS_EXITED, uResult);
	}
	if(!IsReady(uId))
	{
		(void)KillProcess(uId);
		return Fail("break, ready", 1, 0);
	}
	for(uint uSpin = uRandom % 20000; uSpin > 0; uSpin--)
	{
		__asm__ __volatile__ ("pause");
	}
	SYSCONSOLEINFO Info;
	if(!HostedConsole::Break(uId) || !WaitForConsole("break, wait", uId, &Info))
	{
		return Fail("break", 1, 0);
	}
	if(Info.uResult != PROCESS_EXITED || Info.iExitCode != CTRLC_EXIT_CODE)
	{
		return Fail("break, exit code", CTRLC_EXIT_CODE, Info.uResult ? Info.uResult : (uint)Info.iExitCode);
	}
	return KillProcess(uId) || Fail("break, dismiss", 1, 0);
}

static bool TestKeys(uint uRandom)
{
	const SYSCONSOLESTART Options = { (ushort)(40 + uRandom % 40), 25, true };
	uint uId;
	uint uResult = HostedConsole::Start(gPath, "child keys", &uId, &Options);
	if(uResult != PROCESS_EXITED)
	{
		return Fail("keys, start", PROCESS_EXITED, uResult);
	}
	if(!IsReady(uId))
	{
		(void)KillProcess(uId);
		return Fail("keys, ready", 1, 0);
	}
	KEYPRESS Key;
	memset(&Key, 0, sizeof(Key));
	for(uint uKey = 0; uKey < 26; uKey++)
	{
		Key.cCharacter = (char)('A' + uKey);
		for(uint uTry = 0; !HostedConsole::SendKey(uId, &Key); uTry++) //Full.
		{
			if(uTry == MAX_TIME)
			{
				(void)KillProcess(uId);
				return Fail("keys, send", uKey, 0);
			}
			(void)Sleep(1);
		}
	}
	SYSCONSOLEINFO Info;
	if(!WaitForConsole("keys, wait", uId, &Info))
	{
		return false;
	}
	ushort Cells[132];
	if(!HostedConsole::ReadLines(uId, 1, 1, Cells))
	{
		return Fail("keys, read", 1, 0);
	}
	for(uint uKey = 0; uKey < 26; uKey++)
	{
		if((Cells[uKey] & 0xFF) != 'A' + uKey)
		{
			return Fail("keys, text", 'A' + uKey, Cells[uKey] & 0xFF);
		}
	}
	return KillProcess(uId) || Fail("keys, dismiss", 1, 0);
}

static bool TestThreads(uint uRandom)
{
	uint uIds[8];
	for(uint uThread = 0; uThread < 8; uThread++)
	{
		if(!CreateThread(ChildThread, (void *)(uintptr_t)((uRandom + uThread) % 5), &uIds[uThread]))
		{
			return Fail("thread", 1, 0);
		}
	}
	for(uint uThread = 0; uThread < 8; uThread++)
	{
		int iExitCode = -1;
		const uint uResult = WaitThread(uIds[uThread], MAX_TIME, &iExitCode);
		if(uResult != PROCESS_EXITED || iExitCode != (int)((uRandom + uThread) % 5))
		{
			return Fail("thread, exit code", (uRandom + uThread) % 5, uResult ? uResult : (uint)iExitCode);
		}
	}
	return true;
}

static bool TestEnvironment(uint uRandom)
{
	char sName[ENV_MAX_NAME], sValue[128], sRead[128], sDirectory[APPLICATION_MAX_PATH];
	snprintf(sName, sizeof(sName), "T%u", GetThreadId());
	char sApps[] = "C:\\Apps", sSystem[] = "C:\\System";
	sApps[0] = sSystem[0] = GetApplicationPath()[0]; //There is no C: when the system runs from the CD.
	for(uint uRound = 0; uRound < 50; uRound++)
	{
		const uint uLength = (uRandom + uRound) % 60 + 1;
		memset(sValue, 'a' + uRound % 26, uLength);
		sValue[uLength] = '\0';
		if(!SetEnv(sName, sValue) || !GetEnv(sName, sRead, sizeof(sRead)) || strcmp(sValue, sRead))
		{
			return Fail("environment", uLength, 0);
		}
		if(!SetCurrentDirectory((uRound & 1) ? sApps : sSystem))
		{
			return Fail("directory", 1, 0);
		}
		(void)SysCall(SYS_PROCESS_GETDIRECTORY, (uintptr_t)sDirectory, sizeof(sDirectory));
		if(strnicmp(sDirectory, sApps, sizeof(sDirectory)) && strnicmp(sDirectory, sSystem, sizeof(sDirectory)))
		{
			return Fail("directory, read", 1, 0);
		}
	}
	(void)SetEnv(sName, "");
	return true;
}

static bool TestList(uint uRandom)
{
	PROCESSINFO *pList = (PROCESSINFO *)malloc(MAX_LISTED * sizeof(PROCESSINFO));
	const uint uCount = ListProcesses(pList, MAX_LISTED);
	bool bSelf = false;
	for(uint uProcess = 0; uProcess < uCount && uProcess < MAX_LISTED; uProcess++)
	{
		bSelf |= pList[uProcess].uId == GetProcessId();
	}
	free(pList);
	return bSelf || Fail("list", GetProcessId(), 0);
}

//Either result is right: what counts is that the kernel and everything else goes on.
static bool TestText(uint uRandom)
{
	PipedProcess Process;
	uint uResult = Process.Start(gPath, "child text");
	if(uResult != PROCESS_EXITED)
	{
		return Fail("text, start", PROCESS_EXITED, uResult);
	}
	char sText[1024];
	while((uResult = Process.Read(sText, sizeof(sText), MAX_TIME)) != 0)
	{
		if(uResult == PIPE_TIMEOUT || uResult == PIPE_ERROR)
		{
			return Fail("text, read", 0, uResult);
		}
	}
	uResult = Process.Close();
	return uResult == PROCESS_EXITED || uResult == PROCESS_CRASHED || Fail("text, result", PROCESS_EXITED, uResult);
}

static bool TestWindow(uint uRandom)
{
	if(gNoWindows || !Desktop::IsRunning())
	{
		return true;
	}
	char sArguments[64];
	snprintf(sArguments, sizeof(sArguments), "child window %u", uRandom);
	uint uId;
	const uint uResult = StartApplication(gPath, sArguments, &uId);
	if(uResult != PROCESS_EXITED)
	{
		return Fail("window, start", PROCESS_EXITED, uResult);
	}
	return WaitUntilGone("window, wait", uId);
}

static TEST gTests[] = {
	{ "Run a process", TestRun, 0, 0 },
	{ "Arguments", TestArguments, 0, 0 },
	{ "Crash", TestCrash, 0, 0 },
	{ "Read a pipe", TestPipe, 0, 0 },
	{ "Write an input", TestInput, 0, 0 },
	{ "Clipboard", TestClipboard, 0, 0 },
	{ "Close a pipe", TestPipeClose, 0, 0 },
	{ "Kill a process", TestKill, 0, 0 },
	{ "Exit with threads", TestThreadsLeft, 0, 0 },
	{ "CTRL+C", TestBreak, 0, 0 },
	{ "Keys", TestKeys, 0, 0 },
	{ "Threads", TestThreads, 0, 0 },
	{ "Environment", TestEnvironment, 0, 0 },
	{ "List processes", TestList, 0, 0 },
	{ "Text without end", TestText, 0, 0 },
	{ "Windows", TestWindow, 0, 0 }
};
#define TEST_COUNT	(sizeof(gTests) / sizeof(gTests[0]))

static int Worker(void *pArgument)
{
	uint uSeed = (uint)(uintptr_t)pArgument * 7919 + GetTickCount();
	while(!gStop)
	{
		TEST *pTest = &gTests[Random(&uSeed) % TEST_COUNT];
		const uint uStart = GetTickCount();
		(void)pTest->pRun(Random(&uSeed));
		(void)AtomicAdd(&pTest->uCount, 1);
		(void)AtomicAdd(&pTest->uTime, GetTickCount() - uStart);
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The memory that is in use, once it does not change any more: what ended is freed a moment later.
static ui64 SettledMemory(void)
{
	SYSMEMORYINFO Info;
	ui64 uBefore = 0;
	for(uint uTry = 0; uTry < 20; uTry++)
	{
		(void)Sleep(250);
		GetMemoryInfo(&Info);
		if(Info.Status.uBytesUsed == uBefore)
		{
			break;
		}
		uBefore = Info.Status.uBytesUsed;
	}
	return uBefore;
}

extern "C" int ApplicationMain(void)
{
	char sWord[32];
	strcpy(gPath, GetApplicationPath());
	const char *sRest = GetArguments();
	uint uSeconds = DEFAULT_SECONDS;
	uint uThreads = DEFAULT_THREADS;
	if(NextArgument(&sRest, sWord, sizeof(sWord)))
	{
		if(!strcmp(sWord, "child"))
		{
			return Child(sRest);
		}
		uSeconds = (uint)atoi(sWord);
	}
	if(NextArgument(&sRest, sWord, sizeof(sWord)))
	{
		uThreads = (uint)atoi(sWord);
	}
	gNoWindows = NextArgument(&sRest, sWord, sizeof(sWord)) && !strcmp(sWord, "nowindows");
	uThreads = (uThreads < 1) ? 1 : (uThreads > MAX_THREADS) ? MAX_THREADS : uThreads;

	printf("\n%u threads for %u s, on %u CPUs:\n", uThreads, uSeconds, GetCpuCount());
	for(uint uTest = 0; uTest < TEST_COUNT; uTest++)
	{
		(void)gTests[uTest].pRun(uTest); //Once, so that what stays in memory is there.
	}
	void *pOwn = malloc(OWN_HEAP); //The heap of this process only grows. Let it do that now, so that the rest is what the kernel has kept.
	if(pOwn)
	{
		free(pOwn);
	}
	const ui64 uMemory = SettledMemory();
	const uint uProcesses = ListProcesses(NULL, 0);

	uint uIds[MAX_THREADS];
	for(uint uThread = 0; uThread < uThreads; uThread++)
	{
		if(!CreateThread(Worker, (void *)(uintptr_t)(uThread + 1), &uIds[uThread]))
		{
			uThreads = uThread;
		}
	}
	(void)Sleep(uSeconds * 1000);
	const bool bBroken = Keyboard::KillCommand();
	gStop = true;
	for(uint uThread = 0; uThread < uThreads; uThread++)
	{
		int iExitCode;
		if(WaitThread(uIds[uThread], MAX_TIME * 3, &iExitCode) != PROCESS_EXITED)
		{
			(void)Fail("end of a thread", PROCESS_EXITED, PROCESS_RUNNING);
		}
	}

	uint uTotal = 0;
	for(uint uTest = 0; uTest < TEST_COUNT; uTest++)
	{
		const uint uCount = gTests[uTest].uCount;
		uTotal += uCount;
		printf("%-18s %6u times, %5u ms each\n", gTests[uTest].sName, uCount, uCount ? gTests[uTest].uTime / uCount : 0);
	}
	const ui64 uAfter = SettledMemory();
	const uint uLeft = ListProcesses(NULL, 0);
	if(uLeft > uProcesses) //Others can have ended meanwhile.
	{
		(void)Fail("processes at the end", uProcesses, uLeft);
	}
	if(uAfter > uMemory + MAX_LEAK)
	{
		(void)Fail("KB in use at the end", (uint)(uMemory / 1024), (uint)(uAfter / 1024));
	}
	printf("Memory in use: %u KB before, %u KB after.\n", (uint)(uMemory / 1024), (uint)(uAfter / 1024));
	printf("ProcStress%s: %u tests, %u failed.\n", bBroken ? " (stopped)" : "", uTotal, gFailed);
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
