/*
    SQLite, from https://sqlite.org: the amalgamation in Original, as it came, with the settings for TediOS. SQLiteFiles.cpp is
    the part that SQLite calls the VFS: how it reads and writes files on TediOS.

    To update: replace Original/sqlite3.c and sqlite3.h with those of a newer amalgamation.
*/

#define SQLITE_OS_OTHER				1	//No Unix or Windows: SQLiteFiles.cpp.
#define SQLITE_THREADSAFE			0	//Use one connection from one thread at a time.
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
#define NDEBUG						1

#include "Original/sqlite3.c"
