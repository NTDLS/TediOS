////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Signals. TediOS has none: a process can only raise() them itself, CTRL+C is a SIGINT once the process looks for it, and alarm() raises one later.
    This replaces signal.c of newlib, where each thread has handlers of its own. Here they are for the whole process, as POSIX wants it, and a
        handler runs in the thread that raises the signal.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <signal.h>
#include <stdio.h>
#include <time.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static struct sigaction gActions[NSIG]; //All zeros is SIG_DFL.
static Mutex gActionsLock;

//What a signal does without a handler. For another process, every signal that can end one ends it.
int kill(pid_t iProcess, int iSignal)
{
	const bool bThis = iProcess == 0 || iProcess == getpid();
	if(iSignal < 0 || iSignal >= NSIG)
	{
		return Newlib::Fail(EINVAL);
	}
	if(!bThis)
	{
		if(iSignal == 0)
		{
			return (WaitProcess(iProcess, 0, NULL) == PROCESS_NOT_FOUND) ? Newlib::Fail(ESRCH) : 0;
		}
		return KillProcess(iProcess) ? 0 : Newlib::Fail(ESRCH);
	}
	char sReason[64];
	switch(iSignal)
	{
		case 0:
		case SIGCHLD:
		case SIGCONT:
		case SIGURG:
		case SIGWINCH:
			return 0;
		case SIGABRT:
			SysCall(SYS_ABORT, (uintptr_t)"abort() was called");
			break;
		case SIGILL:
		case SIGFPE:
		case SIGSEGV:
		case SIGBUS:
			siprintf(sReason, "It raised the signal %d", iSignal);
			SysCall(SYS_ABORT, (uintptr_t)sReason);
			break;
		default:
			_exit(128 + iSignal);
	}
	return 0;
}

bool Newlib::CheckBreak(void)
{
	if(!SysCall(SYS_KBD_GETBREAK))
	{
		return false;
	}
	raise(SIGINT); //Without a handler, this ends the process. The key stays pressed then, for the process that started this one.
	SysCall(SYS_KBD_SETBREAK, false);
	errno = EINTR;
	return true;
}

int sigaction(int iSignal, const struct sigaction *pNew, struct sigaction *pOld)
{
	if(iSignal <= 0 || iSignal >= NSIG || iSignal == SIGKILL || iSignal == SIGSTOP)
	{
		return Newlib::Fail(EINVAL);
	}
	MutexGuard Guard(&gActionsLock);
	const struct sigaction Old = gActions[iSignal];
	if(pNew)
	{
		gActions[iSignal] = *pNew;
	}
	if(pOld)
	{
		*pOld = Old;
	}
	return 0;
}

//The handler is only for one signal, as it always was in newlib. With sigaction() it stays.
_sig_func_ptr signal(int iSignal, _sig_func_ptr pHandler)
{
	struct sigaction New;
	struct sigaction Old;
	memset(&New, 0, sizeof(New));
	New.sa_handler = pHandler;
	New.sa_flags = SA_RESETHAND;
	return (sigaction(iSignal, &New, &Old) == 0) ? Old.sa_handler : SIG_ERR;
}

int raise(int iSignal)
{
	if(iSignal <= 0 || iSignal >= NSIG)
	{
		return Newlib::Fail(EINVAL);
	}
	gActionsLock.Lock();
	const struct sigaction Action = gActions[iSignal];
	if((Action.sa_flags & SA_RESETHAND) && Action.sa_handler != SIG_IGN)
	{
		memset(&gActions[iSignal], 0, sizeof(gActions[iSignal]));
	}
	gActionsLock.Unlock(); //The handler may set another one, or never return.
	if(Action.sa_handler == SIG_DFL)
	{
		return kill(getpid(), iSignal);
	}
	if(Action.sa_handler == SIG_IGN)
	{
		return 0;
	}
	if(Action.sa_flags & SA_SIGINFO)
	{
		siginfo_t Info;
		memset(&Info, 0, sizeof(Info));
		Info.si_signo = iSignal;
		Info.si_code = SI_USER;
		Info.si_pid = getpid();
		Action.sa_sigaction(iSignal, &Info, NULL);
	}
	else{
		Action.sa_handler(iSignal);
	}
	return 0;
}

//A handler always runs on the stack of the thread.
int sigaltstack(const stack_t *__restrict, stack_t *__restrict pOld)
{
	if(pOld)
	{
		memset(pOld, 0, sizeof(*pOld));
		pOld->ss_flags = SS_DISABLE;
	}
	return 0;
}

//Nothing sends a signal from outside, so there is nothing to keep back.
int sigprocmask(int, const sigset_t *, sigset_t *pOld)
{
	if(pOld)
	{
		sigemptyset(pOld);
	}
	return 0;
}

int pthread_sigmask(int iHow, const sigset_t *pNew, sigset_t *pOld)
{
	return sigprocmask(iHow, pNew, pOld);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static pthread_mutex_t gAlarmLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gAlarmChanged = PTHREAD_COND_INITIALIZER;
static struct timespec gAlarmTime;	//When it goes off. All zeros if there is none.
static bool gbAlarmThread;			//One waits for it.

static bool IsAlarmSet(void)
{
	return gAlarmTime.tv_sec || gAlarmTime.tv_nsec;
}

//In milliseconds, 0 if it is over.
static long GetAlarmTime(void)
{
	struct timespec Now;
	clock_gettime(CLOCK_MONOTONIC, &Now);
	const long iTime = (gAlarmTime.tv_sec - Now.tv_sec) * 1000 + (gAlarmTime.tv_nsec - Now.tv_nsec) / 1000000;
	return (iTime > 0) ? iTime : 0;
}

//Runs only while there is an alarm.
static void *WaitForAlarm(void *)
{
	pthread_mutex_lock(&gAlarmLock);
	while(IsAlarmSet())
	{
		if(GetAlarmTime() > 0)
		{
			pthread_cond_clockwait(&gAlarmChanged, &gAlarmLock, CLOCK_MONOTONIC, &gAlarmTime);
			continue;
		}
		memset(&gAlarmTime, 0, sizeof(gAlarmTime));
		pthread_mutex_unlock(&gAlarmLock);
		raise(SIGALRM); //The handler may call alarm() again.
		pthread_mutex_lock(&gAlarmLock);
	}
	gbAlarmThread = false;
	pthread_mutex_unlock(&gAlarmLock);
	return NULL;
}

//Other than elsewhere, the handler runs in another thread, and no call returns early for it.
unsigned alarm(unsigned uSeconds)
{
	pthread_mutex_lock(&gAlarmLock);
	const unsigned uLeft = IsAlarmSet() ? (unsigned)((GetAlarmTime() + 999) / 1000) : 0;
	memset(&gAlarmTime, 0, sizeof(gAlarmTime));
	if(uSeconds)
	{
		clock_gettime(CLOCK_MONOTONIC, &gAlarmTime);
		gAlarmTime.tv_sec += uSeconds;
		if(!gbAlarmThread)
		{
			pthread_t Thread;
			gbAlarmThread = pthread_create(&Thread, NULL, WaitForAlarm, NULL) == 0;
			if(gbAlarmThread)
			{
				pthread_detach(Thread);
			}
		}
	}
	pthread_cond_signal(&gAlarmChanged);
	pthread_mutex_unlock(&gAlarmLock);
	return uLeft;
}
