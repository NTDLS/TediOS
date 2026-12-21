/*
    SQLite, from https://sqlite.org: the amalgamation in Original, as it came, with the settings for TediOS. SQLiteFiles.cpp is
    the part that SQLite calls the VFS: how it reads and writes files on TediOS.

    To update: replace Original/sqlite3.c and sqlite3.h with those of a newer amalgamation.
*/

#define SQLITE_OS_OTHER				1	//No Unix or Windows: SQLiteFiles.cpp.
#define SQLITE_THREADSAFE			1	//Threads can share a connection: SQLite locks it with the mutexes of SQLiteMutex.cpp.
#define SQLITE_TEMP_STORE			3	//Temporary tables and indexes are in memory, never in files.
#define SQLITE_OMIT_WAL				1	//That needs memory that processes share.
#define SQLITE_OMIT_LOAD_EXTENSION	1
#define SQLITE_OMIT_LOCALTIME		1	//The time of the user comes from Preferences.yaml, SQLite does not know that.
#define SQLITE_OMIT_DEPRECATED		1
#define SQLITE_OMIT_SHARED_CACHE	1
#define SQLITE_MAX_MMAP_SIZE		0
#define SQLITE_DEFAULT_MEMSTATUS	0
#define SQLITE_ENABLE_FTS5			1	//Searching for words in text.
#define SQLITE_ENABLE_RTREE			1	//Searching in areas.
#define SQLITE_ENABLE_MATH_FUNCTIONS	1	//sin(), log(), pow() and the others, with CRuntime/Math.c.
#define SQLITE_DQS					0	//"text" is a name, 'text' is text, like in other databases.
#define SQLITE_DEFAULT_PAGE_SIZE	65536	//Each write to a file is a command to the disk, which takes about as long for 64 KB as for
#define SQLITE_MAX_DEFAULT_PAGE_SIZE	65536	//	4 KB: large pages write a lot of data many times faster. PRAGMA page_size changes it.
#define NDEBUG						1

//SQLite has mutexes for Unix and Windows, and else ones that do nothing: sqlite3NoopMutex(). Its definition has (void) and the calls
//	have (), so this macro can tell them apart: the definition keeps its code under another name, and the calls get the mutexes of
//	TediOS. That way sqlite3.c stays as it came.
struct sqlite3_mutex_methods;
const struct sqlite3_mutex_methods *TediosMutexMethods(void);	//SQLiteMutex.cpp
#define sqlite3NoopMutex(x)			SQLITE_NOOP_MUTEX_##x
#define SQLITE_NOOP_MUTEX_void		NoopMutexUnused(void)
#define SQLITE_NOOP_MUTEX_			TediosMutexMethods()

//The busy handler of sqlite3_busy_timeout() counts the time that it means to sleep, not the time that went by. The one of TediOS
//	waits until a lock is given back, which is often sooner, so it counts the real time: TediosBusyWait() in SQLiteFiles.cpp. The
//	macro renames the definition in sqlite3.c, which has "(", and leaves the name where sqlite3_busy_timeout() takes its address.
int TediosBusyWait(void *pDb, int iTimeout, int iCount);
#define sqliteDefaultBusyCallback(...)	DefaultBusyCallbackUnused(__VA_ARGS__)
static int (sqliteDefaultBusyCallback)(void *pDb, int iCount);

#include "Original/sqlite3.c"

static int (sqliteDefaultBusyCallback)(void *pDb, int iCount)
{
	(void)DefaultBusyCallbackUnused;
	return TediosBusyWait(pDb, ((sqlite3 *)pDb)->busyTimeout, iCount);
}

//For SQLiteFiles.cpp: the connection that uses a database file now, and how long it may wait for a lock (sqlite3_busy_timeout(),
//	0 if it may not). pBusyArg is what SQLite gave the file with SQLITE_FCNTL_BUSYHANDLER: the BtShared of the database.
void *TediosConnection(void *pBusyArg, int *pTimeout)
{
	sqlite3 *pDb = ((BtShared *)pBusyArg)->db;
	*pTimeout = pDb ? pDb->busyTimeout : 0;
	return pDb;
}
