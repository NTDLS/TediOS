////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests the threads of the C++ library, and with them those of POSIX in Newlib (Pthreads.cpp) and thread_local. "ThreadTest" displays each test that
        failed, and exits with 1 if there was one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <pthread.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define THREADS		8

#define CHECK(bGood)	Check(bGood, #bGood, __LINE__)

using std::chrono::milliseconds;
using std::chrono::steady_clock;

static std::atomic<int> gTests;
static std::atomic<int> gFailed;

static void Check(bool bGood, const char *sWhat, int iLine)
{
	gTests++;
	if(!bGood)
	{
		gFailed++;
		printf("Line %d failed: %s\n", iLine, sWhat);
	}
}

//Runs the function in several threads at once, and waits for all of them.
static void RunAll(const std::function<void(int)> &Function)
{
	std::vector<std::thread> Threads;
	for(int iThread = 0; iThread < THREADS; iThread++)
	{
		Threads.emplace_back(Function, iThread);
	}
	for(std::thread &Thread : Threads)
	{
		Thread.join();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestMutex(void)
{
	std::mutex Lock;
	std::recursive_mutex Again;
	int iCount = 0;
	int iTwice = 0;
	RunAll([&](int) {
		for(int iRound = 0; iRound < 20000; iRound++)
		{
			std::lock_guard<std::mutex> Guard(Lock);
			iCount++;
		}
		for(int iRound = 0; iRound < 2000; iRound++)
		{
			std::lock_guard<std::recursive_mutex> First(Again);
			std::lock_guard<std::recursive_mutex> Second(Again);
			iTwice++;
		}
	});
	CHECK(iCount == THREADS * 20000);
	CHECK(iTwice == THREADS * 2000);

	Lock.lock();
	std::thread([&] { CHECK(!Lock.try_lock()); }).join();
	Lock.unlock();

	std::timed_mutex Timed;
	Timed.lock();
	std::thread([&] {
		const auto Start = steady_clock::now();
		CHECK(!Timed.try_lock_for(milliseconds(50)));
		CHECK(steady_clock::now() - Start >= milliseconds(49));
	}).join();
	Timed.unlock();
	CHECK(Timed.try_lock_for(milliseconds(50)));
	Timed.unlock();
}

//Two producers and the others consume, so all of them wait for each other often.
static void TestCondition(void)
{
	const int iEach = 5000;
	std::mutex Lock;
	std::condition_variable Changed;
	std::queue<int> Queue;
	int iEnded = 0;
	std::atomic<long long> iSum(0);
	RunAll([&](int iThread) {
		if(iThread < 2)
		{
			for(int iItem = 1; iItem <= iEach; iItem++)
			{
				std::unique_lock<std::mutex> Guard(Lock);
				Changed.wait(Guard, [&] { return Queue.size() < 10; });
				Queue.push(iItem);
				Guard.unlock();
				Changed.notify_all();
			}
			std::lock_guard<std::mutex> Guard(Lock);
			iEnded++;
			Changed.notify_all();
			return;
		}
		for(;;)
		{
			std::unique_lock<std::mutex> Guard(Lock);
			Changed.wait(Guard, [&] { return !Queue.empty() || iEnded == 2; });
			if(Queue.empty())
			{
				return;
			}
			iSum += Queue.front();
			Queue.pop();
			Guard.unlock();
			Changed.notify_all();
		}
	});
	CHECK(iSum == 2ll * iEach * (iEach + 1) / 2);

	std::unique_lock<std::mutex> Guard(Lock);
	const auto Start = steady_clock::now();
	CHECK(!Changed.wait_for(Guard, milliseconds(50), [] { return false; }));
	CHECK(steady_clock::now() - Start >= milliseconds(49));
	CHECK(Changed.wait_until(Guard, std::chrono::system_clock::now() - milliseconds(5)) == std::cv_status::timeout);
}

static void TestShared(void)
{
	std::shared_mutex Lock;
	int iFirst = 0;
	int iSecond = 0;
	std::atomic<int> iReaders(0);
	std::atomic<int> iMost(0);
	std::atomic<bool> bGood(true);
	RunAll([&](int iThread) {
		for(int iRound = 0; iRound < 1000; iRound++)
		{
			if(iThread < 2)
			{
				std::unique_lock<std::shared_mutex> Guard(Lock);
				iFirst++;
				iSecond++;
			}
			else{
				std::shared_lock<std::shared_mutex> Guard(Lock);
				const int iNow = ++iReaders;
				if(iNow > iMost)
				{
					iMost = iNow;
				}
				if(iFirst != iSecond)
				{
					bGood = false;
				}
				iReaders--;
			}
		}
	});
	CHECK(bGood);
	CHECK(iFirst == 2000);
	printf("Most readers at once: %d\n", (int)iMost);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Owned {
public:
	Owned(void) { iCreated++; }
	~Owned(void) { iDeleted++; }

	std::string Text;
	static std::atomic<int> iCreated;
	static std::atomic<int> iDeleted;
};

std::atomic<int> Owned::iCreated;
std::atomic<int> Owned::iDeleted;

struct alignas(64) ALIGNED {
	int iValue;
};

static thread_local int tiStarted = 42;
static thread_local int tiZero;
static thread_local const char *tsText = "text";	//An address, which the kernel or the linker has to fill in.
static thread_local ALIGNED tAligned = { 7 };
static thread_local Owned tOwned;
static __thread long tiOld = 5;

static void TestThreadLocal(void)
{
	tiStarted = 1;
	tiZero = 2;
	tiOld = 3;
	std::atomic<bool> bGood(true);
	RunAll([&](int iThread) {
		bool bOk = tiStarted == 42 && tiZero == 0 && tiOld == 5 && tAligned.iValue == 7 && std::string(tsText) == "text";
		bOk &= ((uintptr_t)&tAligned & 63) == 0;
		tOwned.Text = "thread " + std::to_string(iThread);
		errno = iThread;
		for(int iRound = 0; iRound < 200; iRound++)
		{
			tiStarted = iThread * 1000 + iRound;
			tiZero = -tiStarted;
			std::this_thread::yield();
			bOk &= tiZero == -(iThread * 1000 + iRound) && errno == iThread;
		}
		bOk &= tOwned.Text == "thread " + std::to_string(iThread);
		if(!bOk)
		{
			bGood = false;
		}
	});
	CHECK(bGood);
	CHECK(tiStarted == 1 && tiZero == 2 && tiOld == 3);
	CHECK(((uintptr_t)&tAligned & 63) == 0);
	CHECK(Owned::iCreated == THREADS && Owned::iDeleted == THREADS);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int SlowStatic(std::atomic<int> *pCalls)
{
	(*pCalls)++;
	std::this_thread::sleep_for(milliseconds(20));
	return 9;
}

static void TestOnce(void)
{
	std::once_flag Flag;
	std::atomic<int> iOnce(0);
	std::atomic<int> iStatic(0);
	std::atomic<int> iSum(0);
	RunAll([&](int) {
		std::call_once(Flag, [&] {
			std::this_thread::sleep_for(milliseconds(20));
			iOnce++;
		});
		if(iOnce != 1)
		{
			iOnce = 100;
		}
		static int iValue = SlowStatic(&iStatic);
		iSum += iValue;
	});
	CHECK(iOnce == 1 && iStatic == 1 && iSum == THREADS * 9);
}

//Every thread throws many at the same time: finding the function that catches it is for all of them together.
static void TestExceptions(void)
{
	std::atomic<int> iCaught(0);
	RunAll([&](int iThread) {
		for(int iRound = 0; iRound < 300; iRound++)
		{
			try {
				throw std::runtime_error(std::to_string(iThread * 1000 + iRound));
			}
			catch(const std::exception &Error) {
				iCaught += (Error.what() == std::to_string(iThread * 1000 + iRound)) ? 1 : 0;
			}
		}
	});
	CHECK(iCaught == THREADS * 300);
}

static void TestFuture(void)
{
	std::future<int> Result = std::async(std::launch::async, [] { return 17; });
	CHECK(Result.get() == 17);
	std::future<int> Fails = std::async(std::launch::async, []() -> int { throw std::logic_error("no"); });
	bool bThrown = false;
	try {
		(void)Fails.get();
	}
	catch(const std::logic_error &) {
		bThrown = true;
	}
	CHECK(bThrown);
	std::promise<std::string> Promise;
	std::future<std::string> Text = Promise.get_future();
	CHECK(Text.wait_for(milliseconds(10)) == std::future_status::timeout);
	std::thread([&] { Promise.set_value("done"); }).join();
	CHECK(Text.get() == "done");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void *BigStack(void *pResult)
{
	volatile char Big[4 * 1024 * 1024];
	for(size_t uByte = 0; uByte < sizeof(Big); uByte += 4096)
	{
		Big[uByte] = 1;
	}
	*(int *)pResult = Big[4096] + 1;
	return pResult;
}

static void TestPosix(void)
{
	pthread_attr_t Attributes;
	pthread_attr_init(&Attributes);
	CHECK(pthread_attr_setstacksize(&Attributes, 8 * 1024 * 1024) == 0);
	pthread_t uThread;
	int iValue = 0;
	void *pResult = NULL;
	CHECK(pthread_create(&uThread, &Attributes, BigStack, &iValue) == 0);
	CHECK(pthread_join(uThread, &pResult) == 0 && pResult == &iValue && iValue == 2);
	CHECK(pthread_join(uThread, NULL) == ESRCH);
	CHECK(pthread_join(pthread_self(), NULL) == EDEADLK);

	pthread_barrier_t Barrier;
	pthread_barrier_init(&Barrier, NULL, THREADS);
	std::atomic<int> iSerial(0);
	std::atomic<int> iArrived(0);
	std::atomic<bool> bGood(true);
	RunAll([&](int) {
		for(int iRound = 1; iRound <= 50; iRound++)
		{
			iArrived++;
			if(pthread_barrier_wait(&Barrier) == PTHREAD_BARRIER_SERIAL_THREAD)
			{
				iSerial++;
			}
			if(iArrived < iRound * THREADS)
			{
				bGood = false;
			}
			pthread_barrier_wait(&Barrier);
		}
	});
	CHECK(bGood && iSerial == 50);
	CHECK(pthread_barrier_destroy(&Barrier) == 0);
}

//Many short threads, half of them detached. The memory of all has to come back.
static void TestMany(void)
{
	std::atomic<int> iRun(0);
	for(int iRound = 0; iRound < 200; iRound++)
	{
		std::thread([&] { iRun++; }).detach();
		std::thread([&] { iRun++; }).join();
	}
	for(int iWait = 0; iWait < 500 && iRun < 400; iWait++)
	{
		std::this_thread::sleep_for(milliseconds(10));
	}
	CHECK(iRun == 400);
}

static void Run(const char *sName, void (*pTest)(void))
{
	const auto Start = steady_clock::now();
	const int iBefore = gFailed;
	pTest();
	const long long iTime = std::chrono::duration_cast<milliseconds>(steady_clock::now() - Start).count();
	printf("%-14s %s, %lld ms\n", sName, (gFailed == iBefore) ? "good" : "FAILED", iTime);
	fflush(stdout);
}

int main(void)
{
	printf("%u CPUs\n", std::thread::hardware_concurrency());
	Run("Mutex", TestMutex);
	Run("Condition", TestCondition);
	Run("Shared mutex", TestShared);
	Run("thread_local", TestThreadLocal);
	Run("Once", TestOnce);
	Run("Exceptions", TestExceptions);
	Run("Future", TestFuture);
	Run("POSIX", TestPosix);
	Run("Many", TestMany);
	printf("%d tests, %d failed.\n", (int)gTests, (int)gFailed);
	return gFailed ? 1 : 0;
}
