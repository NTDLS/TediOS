////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Time, environment, signals and other processes.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define _GNU_SOURCE

#include <errno.h>
#include <getopt.h>
#include <limits.h>
#include <process.h>
#include <pwd.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include "Tests.h"

extern char **environ;

static jmp_buf gJump;
static volatile int giSignals;

static void OnSignal(int iSignal)
{
	giSignals += iSignal;
}

static void OnDetailedSignal(int iSignal, siginfo_t *pInfo, void *pContext)
{
	giSignals += (pInfo->si_signo == iSignal && pInfo->si_pid == getpid() && !pContext) ? iSignal : 1000;
}

static void JumpBack(int iDepth)
{
	if(iDepth == 0)
	{
		longjmp(gJump, 5);
	}
	JumpBack(iDepth - 1);
}

static void TestTime(void)
{
	char sText[64];
	struct tm Parts;
	time_t iTime = 1000000000;
	gmtime_r(&iTime, &Parts);
	strftime(sText, sizeof(sText), "%Y-%m-%d %H:%M:%S %a %b %j", &Parts);
	CHECK_TEXT(sText, "2001-09-09 01:46:40 Sun Sep 252");
	localtime_r(&iTime, &Parts);
	CHECK(mktime(&Parts) == iTime);
	memset(&Parts, 0, sizeof(Parts));
	CHECK(strptime("2024-02-29 12:30:00", "%Y-%m-%d %H:%M:%S", &Parts) != NULL && Parts.tm_mday == 29 && Parts.tm_hour == 12);

	//What an application can choose itself: New York, in summer 4 hours behind and in winter 5.
	char *sBefore = strdup(getenv("TZ") ? getenv("TZ") : "");
	setenv("TZ", "EST5EDT,M3.2.0/2,M11.1.0/2", 1);
	tzset();
	strftime(sText, sizeof(sText), "%H:%M %Z", localtime(&iTime));
	CHECK_TEXT(sText, "21:46 EDT");
	iTime = 1700000000;
	strftime(sText, sizeof(sText), "%H:%M %Z", localtime(&iTime));
	CHECK_TEXT(sText, "17:13 EST");
	setenv("TZ", sBefore, 1);
	tzset();
	free(sBefore);

	struct timespec Start;
	struct timespec End;
	struct timeval Now;
	clock_gettime(CLOCK_MONOTONIC, &Start);
	usleep(50000);
	clock_gettime(CLOCK_MONOTONIC, &End);
	const long iMilliseconds = (End.tv_sec - Start.tv_sec) * 1000 + (End.tv_nsec - Start.tv_nsec) / 1000000;
	CHECK(iMilliseconds >= 49 && iMilliseconds < 500);
	CHECK(gettimeofday(&Now, NULL) == 0 && labs((long)(Now.tv_sec - time(NULL))) <= 1 && Now.tv_sec > 1700000000);
	const clock_t iCpu = clock();
	volatile double fSum = 0;
	for(int iStep = 0; iStep < 30000000; iStep++)
	{
		fSum += iStep;
	}
	CHECK(clock() > iCpu);
	struct rusage Usage;
	CHECK(getrusage(RUSAGE_SELF, &Usage) == 0 && Usage.ru_utime.tv_sec * 1000000 + Usage.ru_utime.tv_usec > 0);
}

static void TestEnvironment(void)
{
	CHECK(getenv("CLIBTEST_X") == NULL && setenv("CLIBTEST_X", "a b", 1) == 0 && strcmp(getenv("CLIBTEST_X"), "a b") == 0);
	CHECK(setenv("CLIBTEST_X", "other", 0) == 0 && strcmp(getenv("CLIBTEST_X"), "a b") == 0);
	int iCount = 0;
	for(char **ps = environ; *ps; ps++)
	{
		iCount++;
	}
	CHECK(iCount > 0 && unsetenv("CLIBTEST_X") == 0 && getenv("CLIBTEST_X") == NULL);
}

static void TestSignals(void)
{
	volatile int iTimes = 0;
	const int iJump = setjmp(gJump);
	if(iJump == 0)
	{
		iTimes++;
		JumpBack(20);
	}
	CHECK(iJump == 5 && iTimes == 1);

	signal(SIGUSR1, OnSignal);
	CHECK(raise(SIGUSR1) == 0 && giSignals == SIGUSR1);
	struct sigaction Action;
	struct sigaction Old;
	memset(&Action, 0, sizeof(Action));
	Action.sa_handler = OnSignal;
	sigemptyset(&Action.sa_mask);
	giSignals = 0;
	CHECK(sigaction(SIGTERM, &Action, NULL) == 0 && raise(SIGTERM) == 0 && raise(SIGTERM) == 0 && giSignals == 2 * SIGTERM);
	Action.sa_handler = SIG_IGN;
	CHECK(sigaction(SIGTERM, &Action, &Old) == 0 && Old.sa_handler == OnSignal && raise(SIGTERM) == 0 && giSignals == 2 * SIGTERM);
	Action.sa_sigaction = OnDetailedSignal;
	Action.sa_flags = SA_SIGINFO | SA_RESETHAND;
	giSignals = 0;
	CHECK(sigaction(SIGTERM, &Action, NULL) == 0 && raise(SIGTERM) == 0 && giSignals == SIGTERM);
	CHECK(sigaction(SIGTERM, NULL, &Old) == 0 && Old.sa_handler == SIG_DFL);

	//The handler runs in another thread. The second alarm replaces the first one, and the third never comes.
	signal(SIGALRM, OnSignal);
	giSignals = 0;
	CHECK(alarm(60) == 0 && alarm(1) == 60);
	usleep(500000);
	CHECK(giSignals == 0);
	usleep(1000000);
	CHECK(giSignals == SIGALRM);
	CHECK(alarm(1) == 0 && alarm(0) == 1);
	usleep(1200000);
	CHECK(giSignals == SIGALRM);
}

//Files as memory, the disk, and what the system says about itself.
static void TestUnix(void)
{
	const char *sPath = "clibtest_map.txt";
	const int iPage = getpagesize();
	char sText[16] = "";
	int iFile = open(sPath, O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(iFile >= 0 && ftruncate(iFile, iPage + 5) == 0 && pwrite(iFile, "Hello", 5, iPage) == 5);
	char *pRead = (char *)mmap(NULL, 5, PROT_READ, MAP_PRIVATE, iFile, iPage);
	CHECK(pRead != MAP_FAILED && memcmp(pRead, "Hello", 5) == 0 && (uintptr_t)pRead % iPage == 0);
	CHECK(munmap(pRead, 5) == 0 && munmap(pRead, 5) == -1 && errno == EINVAL);

	//What is after the end of the file is zero, and the file does not get larger. It is written after its own number was closed.
	char *pWrite = (char *)mmap(NULL, 2 * iPage, PROT_READ | PROT_WRITE, MAP_SHARED, iFile, 0);
	CHECK(pWrite != MAP_FAILED && pWrite[iPage + 5] == 0 && pWrite[2 * iPage - 1] == 0);
	pWrite[iPage] = 'J';
	CHECK(msync(pWrite, 2 * iPage, MS_SYNC) == 0 && pread(iFile, sText, 5, iPage) == 5);
	CHECK_TEXT(sText, "Jello");
	pWrite[iPage] = 'C';
	close(iFile);
	CHECK(munmap(pWrite, 2 * iPage) == 0);
	struct stat Info;
	iFile = open(sPath, O_RDONLY);
	CHECK(pread(iFile, sText, 5, iPage) == 5 && fstat(iFile, &Info) == 0 && Info.st_size == iPage + 5);
	CHECK_TEXT(sText, "Cello");

	CHECK(sizeof(Info.st_ino) == 8 && Info.st_ino > 0xFFFFFFFF);

	struct statvfs Disk;
	struct statvfs Same;
	CHECK(statvfs(sPath, &Disk) == 0 && Disk.f_blocks > Disk.f_bfree && Disk.f_bfree > 0);
	CHECK(fstatvfs(iFile, &Same) == 0 && Same.f_blocks == Disk.f_blocks && Same.f_fsid == Disk.f_fsid);
	CHECK(statvfs("no such file", &Disk) == -1 && errno == ENOENT);
	close(iFile);
	unlink(sPath);
	CHECK(mmap(NULL, 5, PROT_READ, MAP_PRIVATE, -1, 0) == MAP_FAILED && errno == EBADF);
	char *pMemory = (char *)mmap(NULL, 100000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(pMemory != MAP_FAILED && pMemory[99999] == 0 && munmap(pMemory, 100000) == 0);

	CHECK(link("a", "b") == -1 && errno == EPERM && symlink("a", "b") == -1 && errno == EPERM);
	struct passwd User;
	struct passwd *pUser;
	CHECK(getpwuid_r(getuid(), &User, sText, sizeof(sText), &pUser) == 0 && pUser == &User && User.pw_dir);
	CHECK(getpwnam_r("nobody", &User, sText, sizeof(sText), &pUser) == 0 && !pUser);

	struct utsname Name;
	CHECK(uname(&Name) == 0 && strcmp(Name.machine, "x86_64") == 0);
	CHECK_TEXT(Name.sysname, "TediOS");
	struct rlimit Limit;
	CHECK(getrlimit(RLIMIT_STACK, &Limit) == 0 && Limit.rlim_cur >= 65536 && getrlimit(99, &Limit) == -1);
	struct winsize Size;
	CHECK(isatty(1) ? (ioctl(1, TIOCGWINSZ, &Size) == 0 && Size.ws_col >= 40 && Size.ws_row >= 10) : ioctl(1, TIOCGWINSZ, &Size) == -1);
}

static void TestProcesses(void)
{
	char sText[128] = "";
	int iStatus = system("clibtest /exit 7");
	CHECK(WIFEXITED(iStatus) && WEXITSTATUS(iStatus) == 7);
	CHECK(system(NULL) != 0 && getpid() > 0 && kill(getpid(), 0) == 0);

	//The other process gets what setenv() has changed. Its output goes to a file.
	const char *sPath = "clibtest_out.txt";
	setenv("CLIBTEST_X", "from setenv", 1);
	iStatus = system("clibtest /env CLIBTEST_X > clibtest_out.txt");
	FILE *pFile = fopen(sPath, "r");
	CHECK(iStatus == 0 && pFile && fgets(sText, sizeof(sText), pFile));
	CHECK_TEXT(sText, "from setenv");
	if(pFile)
	{
		fclose(pFile);
	}
	unsetenv("CLIBTEST_X");
	system("clibtest /env CLIBTEST_X > clibtest_out.txt");
	pFile = fopen(sPath, "r");
	CHECK(pFile && fgets(sText, sizeof(sText), pFile));
	CHECK_TEXT(sText, "(not there)");
	if(pFile)
	{
		fclose(pFile);
	}
	system("clibtest /atexit > clibtest_out.txt");
	pFile = fopen(sPath, "r");
	size_t uRead = pFile ? fread(sText, 1, sizeof(sText) - 1, pFile) : 0;
	sText[uRead] = '\0';
	CHECK(strncmp(sText, "second registeredfirst registered", 33) == 0);
	if(pFile)
	{
		fclose(pFile);
	}
	CHECK(remove(sPath) == 0);
}

#define ARGUMENTS_FILE	"clibtest_args.txt"

//Are these the arguments that "clibtest /args" got?
static int SameArguments(int iCount, char *const *psExpected)
{
	FILE *pFile = fopen(ARGUMENTS_FILE, "rb");
	int bSame = pFile != NULL;
	for(int iWord = 0; iWord < iCount && bSame; iWord++)
	{
		const size_t uSize = strlen(psExpected[iWord]) + 1;
		char *sGot = malloc(uSize);
		bSame = sGot && fread(sGot, 1, uSize, pFile) == uSize && memcmp(sGot, psExpected[iWord], uSize) == 0;
		free(sGot);
	}
	bSame = bSame && fgetc(pFile) == EOF;
	if(pFile)
	{
		fclose(pFile);
	}
	remove(ARGUMENTS_FILE);
	return bSame;
}

//One long argument through spawnv(). uTotal is the length of the whole text that the process gets.
static int RunLong(size_t uTotal)
{
	const size_t uLength = uTotal - strlen("/args " ARGUMENTS_FILE " ");
	char *sLong = malloc(uLength + 1);
	char *psArguments[] = { (char *)"clibtest", (char *)"/args", (char *)ARGUMENTS_FILE, sLong, NULL };
	for(size_t uChar = 0; uChar < uLength; uChar++)
	{
		sLong[uChar] = 'a' + uChar % 23;
	}
	sLong[uLength] = '\0';
	const int iCode = spawnvp(P_WAIT, "clibtest", psArguments);
	const int bGood = iCode == 1 && SameArguments(1, psArguments + 3);
	free(sLong);
	return (iCode == -1) ? -1 : bGood;
}

//The same in a command line for the shell, with something before and behind it.
static int RunCommand(const char *sBefore, size_t uLength, const char *sBehind)
{
	char *sCommand = malloc(strlen(sBefore) + uLength + strlen(sBehind) + 1);
	char *sWord = malloc(uLength + 1);
	memset(sWord, 'w', uLength);
	sWord[uLength] = '\0';
	sprintf(sCommand, "%s%s%s", sBefore, sWord, sBehind);
	(void)system(sCommand);
	const int bGood = SameArguments(1, &sWord);
	free(sWord);
	free(sCommand);
	return bGood;
}

static void TestArguments(void)
{
	char *psWords[] = { (char *)"clibtest", (char *)"/args", (char *)ARGUMENTS_FILE, (char *)"say \"hi\"", (char *)"", (char *)"\"", (char *)"\"\"",
		(char *)"C:\\Files\\", (char *)"C:\\My Files\\", (char *)"-DNAME=\"x y\"", (char *)"a\"b", (char *)" ", (char *)"%PATH%", (char *)"a|b>c<d", (char *)"\t",
		(char *)"@file", (char *)"end", NULL };
	CHECK(spawnvp(P_WAIT, "clibtest", psWords) == 14);
	CHECK(SameArguments(14, psWords + 3));

	static const size_t uTotals[] = { 64, 510, 511, 512, 513, 4095, 4096, 4097, 100 * 1024, ARG_MAX - 2, ARG_MAX - 1 };
	for(size_t uTest = 0; uTest < sizeof(uTotals) / sizeof(uTotals[0]); uTest++)
	{
		CHECK(RunLong(uTotals[uTest]) == 1);
	}
	errno = 0;
	CHECK(RunLong(ARG_MAX) == -1 && errno == E2BIG);
	errno = 0;
	CHECK(RunLong(3 * ARG_MAX) == -1 && errno == E2BIG);
	CHECK(sysconf(_SC_ARG_MAX) == ARG_MAX);

	//As it is typed.
	char *psTyped[] = { (char *)"say \"hi\"", (char *)"", (char *)"C:\\My Files\\", (char *)"ab c", (char *)"a|b" };
	CHECK(WEXITSTATUS(system("clibtest /args " ARGUMENTS_FILE " \"say \"\"hi\"\"\" \"\"  \"C:\\My Files\\\" a\"b c\" \"a|b\"")) == 5);
	CHECK(SameArguments(5, psTyped));
	CHECK(RunCommand("clibtest /args " ARGUMENTS_FILE " ", 100000, ""));
	CHECK(RunCommand("clibtest /args " ARGUMENTS_FILE " ", 100000, " > nul"));
	CHECK(RunCommand("echo x | clibtest /args " ARGUMENTS_FILE " ", 100000, " | sort > nul"));
}

static void TestOptions(void)
{
	char *sArguments[] = { (char *)"test", (char *)"-ab", (char *)"value", (char *)"--long=5", (char *)"rest", NULL };
	static const struct option Options[] = { { "long", required_argument, NULL, 'l' }, { NULL, 0, NULL, 0 } };
	char sFound[8] = "";
	int iOption;
	optind = 1;
	while((iOption = getopt_long(5, sArguments, "ab:", Options, NULL)) != -1)
	{
		strncat(sFound, (char[]){ (char)iOption, 0 }, 1);
		CHECK(iOption != 'b' || strcmp(optarg, "value") == 0);
		CHECK(iOption != 'l' || strcmp(optarg, "5") == 0);
	}
	CHECK_TEXT(sFound, "abl");
	CHECK(optind == 4);
}

void TestSystem(void)
{
	TestTime();
	TestEnvironment();
	TestSignals();
	TestUnix();
	TestProcesses();
	TestArguments();
	TestOptions();
	unsigned char cRandom[32] = { 0 };
	CHECK(getentropy(cRandom, sizeof(cRandom)) == 0 && (cRandom[0] | cRandom[5] | cRandom[9] | cRandom[31]) != 0);
	CHECK(sysconf(_SC_PAGESIZE) == 4096 && sysconf(_SC_NPROCESSORS_ONLN) >= 1);
}
