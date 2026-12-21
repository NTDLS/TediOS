# SQLite

[SQLite](https://sqlite.org) is a database in one file: tables, indexes, transactions and SQL. `SQLITE.BXL` is version 3.55.0, unchanged, with
the settings and the files of TediOS around it.

## The sql command

```
sql [file] ["statements"]
```

- `sql C:\Docs\Shop.db` opens the database, and creates it when it does not exist. Without a file it is in memory, and gone when `sql` exits.
- Statements end with a `;`, and can take several lines: `...>` asks for the rest. Rows are displayed in columns, cut off with `~` after 40
  characters.
- `sql Shop.db "SELECT count(*) FROM orders;"` runs the statements, displays what they give and exits, with exit code 1 when one failed.
- Ctrl+C stops a statement that takes long, or forgets what was typed.
- When another connection has the database, a statement waits up to 10 seconds for it.

| Command | What it does |
|---|---|
| `.tables` | The names of the tables and views |
| `.schema [table]` | The statements that made them |
| `.open <file>` | Opens another database |
| `.read <file>` | Runs the statements in a file |
| `.databases` | The file that is open |
| `.help` | These commands |
| `.quit`, `.exit` | Exits |

```
sql> CREATE TABLE p(name TEXT, age INT);
sql> INSERT INTO p VALUES ('Ann', 31), ('Bob', 4);
2 rows changed
sql> SELECT name, age * 2 AS twice FROM p
   ...> ORDER BY age;
name  twice
----  -----
Bob   8
Ann   62
2 rows
```

## In an application

Name `SQLite` in the `Build.bat` of the application. It uses [CRuntime](CRuntime.md) by itself.

```bat
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" SHOP SQLite
```

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/SQLite/sqlite3.h"

extern "C" int ApplicationMain(void)
{
	sqlite3 *pDb = NULL;
	if(sqlite3_open("C:\\AppData\\Shop\\Shop.db", &pDb) != SQLITE_OK)
	{
		printf("\n%s", sqlite3_errmsg(pDb));
		sqlite3_close(pDb);
		return 1;
	}
	sqlite3_exec(pDb, "CREATE TABLE IF NOT EXISTS orders(id INTEGER PRIMARY KEY, item TEXT, price REAL);", NULL, NULL, NULL);

	sqlite3_stmt *pInsert = NULL;
	sqlite3_prepare_v2(pDb, "INSERT INTO orders(item, price) VALUES (?, ?)", -1, &pInsert, NULL);
	sqlite3_bind_text(pInsert, 1, "Tea", -1, SQLITE_STATIC);
	sqlite3_bind_double(pInsert, 2, 3.5);
	sqlite3_step(pInsert);
	sqlite3_finalize(pInsert);

	sqlite3_stmt *pSelect = NULL;
	sqlite3_prepare_v2(pDb, "SELECT item, price FROM orders", -1, &pSelect, NULL);
	while(sqlite3_step(pSelect) == SQLITE_ROW)
	{
		printf("\n%s costs %s", sqlite3_column_text(pSelect, 0), sqlite3_column_text(pSelect, 1));
	}
	sqlite3_finalize(pSelect);
	sqlite3_close(pDb);
	return 0;
}
```

The whole C API of SQLite is there, see [its documentation](https://sqlite.org/cintro.html). Paths are those of TediOS, and can be relative to the
current directory. `":memory:"` is a database in memory.

- Many changes go much faster in one transaction: 10,000 rows take 0.1 seconds with `BEGIN` and `COMMIT` around them, while each transaction of
  its own takes about 20 ms.
- Use `?` and `sqlite3_bind_...()` for values, never text put together with `sprintf()`: a `'` in a value would end the text. `sqlite3_mprintf()`
  has `%Q`, which quotes a text.

### SQLite.h: the classes

`#include "../../../Common/SQLite/SQLite.h"` (after `STDLib.H` and `API.h`) gives three classes over the C functions, all in the header. The C
functions stay available: `Db.Handle()` is the `sqlite3 *`.

```cpp
SQLite Db;                                      //Closed when it goes out of scope.
if(!Db.Open("C:\\AppData\\Shop\\Shop.db"))
{
	printf("%s\n", Db.GetError());
	return 1;
}
Db.ExecuteScript("CREATE TABLE IF NOT EXISTS Notes (Id INTEGER PRIMARY KEY, Text TEXT);");

SQLiteParameters Parameters;                    //Values are given by name, never put in the SQL.
Parameters.Add("@Text", "Buy milk");
Db.Execute("INSERT INTO Notes (Text) VALUES (@Text);", &Parameters);
printf("Note %d\n", (int)Db.GetLastInsertId());

SQLiteRecordSet Rows;                           //Declared after Db, so it is closed first.
if(Db.ExecuteQuery(&Rows, "SELECT Id, Text FROM Notes;"))
{
	while(Rows.Next())
	{
		printf("%d %s\n", Rows.GetInt("Id"), Rows.GetString("Text"));
	}
}
```

| | |
|---|---|
| `SQLite` | `Open(path)`, `Close()`, `Execute(sql, &parameters)` for statements without rows, `ExecuteQuery(&rows, sql, &parameters)`, `ExecuteScript(sql)` for several statements, `Begin()`, `Commit()`, `Rollback()`, `GetLastInsertId()`, `GetLastRowCount()`, `GetError()` |
| `SQLiteParameters` | `Add("@Name", value)` for text, `int`, `long long`, `double` and the others, `AddBlob("@Name", data, bytes)`, `AddNull("@Name")`, `Clear()`. As many as are added, with names of any length |
| `SQLiteRecordSet` | `Next()`, then `GetString()`, `GetInt()`, `GetInt64()`, `GetDouble()`, `GetBlob(name, &bytes)`, `GetSize()` and `IsNull()` with the name of a field, which is not case sensitive. `HasField()`, `GetFieldCount()`, `GetFieldName()` |

There are no exceptions in TediOS. What can fail gives `false`, and `GetError()` of the `SQLite` (or the record set) says why. A field that is not
there gives 0 or an empty text and an error. `GetString()` and `GetBlob()` are only good until the next `Next()`: copy them to keep them. An empty blob is not NULL: `GetBlob()` gives NULL for both, `IsNull()` and `GetSize()` tell them apart. `NULL` gives an empty text, and
`IsNull()` tells them apart.

`notes` (`Source/Apps/Notes/Source/Entry.cpp`) is a complete small example: a list of notes in `C:\AppData\Notes\Notes.db` with `notes`,
`notes add <text>`, `notes find <text>` and `notes del <number>`.

## What is there

| Part | |
|---|---|
| SQL | Everything of SQLite: joins, views, triggers, window functions, common table expressions, `UPSERT`, `RETURNING`, `VACUUM`, `ATTACH` |
| [JSON](https://sqlite.org/json1.html) | `json_extract()`, `->>`, `json_object()` and the others |
| [FTS5](https://sqlite.org/fts5.html) | Searching for words in text: `CREATE VIRTUAL TABLE f USING fts5(body)` |
| [R*Tree](https://sqlite.org/rtree.html) | Searching in areas |
| [Math functions](https://sqlite.org/lang_mathfunc.html) | `sqrt()`, `pow()`, `sin()`, `log()` and the others |
| Dates | `date('now')` and the others are in UTC, from the clock and the time zone of [Preferences.yaml](../API/Preferences.md) |

## Several connections

Several connections can use one database, also in different processes. They take turns as on other systems: many can read at the same time,
and one writes. TediOS has [shared files and locks](../API/Files.md#sharing-a-file) for that, on the bytes that SQLite uses on Unix.

- A connection that has to wait gets `SQLITE_BUSY`, "database is locked", at once. `sqlite3_busy_timeout(pDb, 10000)` makes it wait for up
  to 10 seconds first. `sql` does that. It really waits: the [lock](../API/Files.md#sharing-a-file) sleeps until the other connection
  gives its lock back, and goes on at once then, without using the processor in between. SQLite's busy handler waits the same way
  (`TediosBusyWait()` in `SQLiteFiles.cpp`), with `SYS_FILE_WAITUNLOCK`.
- Only locks that can not keep each other out wait: a connection that wants to write waits for readers to finish, but one that wants to
  start writing (`RESERVED`) while another writes gets `SQLITE_BUSY` at once, because both waiting could last forever. The busy handler
  then waits for it.
- Start a transaction that writes with `BEGIN IMMEDIATE`. With only `BEGIN`, two connections that both read first and then want to write keep
  each other out, and one gets `SQLITE_BUSY` without waiting.
- Threads can share a connection, or each have their own to the same database.
- A process that crashes in a transaction leaves the journal, and loses its locks: the next connection undoes the transaction.

## What is different

`Source/Common/SQLite/SQLite.c` has the settings, `SQLiteFiles.cpp` how SQLite uses files on TediOS (its VFS), and `SQLiteMutex.cpp` the
mutexes, which are those of TediOS. `SQLITE_THREADSAFE` is 1. Databases can be as large as the disk: files and positions are 64 bits.

| | Why |
|---|---|
| No WAL | `PRAGMA journal_mode = WAL` needs memory that processes share. The journal is a file next to the database, like `Shop.db-journal`, which is gone after the transaction |
| Temporary tables are in memory | `SQLITE_TEMP_STORE` is 3: there is no directory for temporary files |
| No `localtime` | SQLite does not know the time zone. `datetime('now')` is UTC |
| No extensions from files | `load_extension()` is left out |
| "text" is a name | `SQLITE_DQS` is 0: text is between single quotes, as in other databases. `"text"` is the name of a column or a table |

### When the power goes out

The kernel has a [write cache](../Kernel/DiskCache.md), so `xSync()` calls `SYS_FILE_SYNC`, which returns when what SQLite wrote is on the disk.
SQLite does that before it changes the database and at the end of each transaction, so a committed transaction is never lost. When the power
goes out in the middle of a transaction, the journal is still there. The next connection that opens the database finds it, and puts the database back as it was
before the transaction. Then the journal is gone.

`sqltest power C:\Power.db` commits transactions until it is stopped. Turning off a virtual machine while it runs, and starting it again, must give
`ok` and `1`:

```
sql C:\Power.db "PRAGMA integrity_check; SELECT count(*) = (SELECT total FROM s) FROM r;"
```

A journal that is only a header may stay behind when the power went out before the database was changed. SQLite sees that it has nothing to undo,
and the next transaction replaces it.

## Tests

`sqltest` runs 278 tests, in memory and in `AppData\SQLTest`: values and the [C functions](CRuntime.md) under them, queries, a deep expression,
shared files and locks that wait, reads at random places of a file of 24 MB, transactions and rollback, a second connection that reads while the
first one writes, a busy timeout in vain and one that a reader in another thread ends, 5 MB of blobs and `VACUUM`, a transaction over two files,
a process that exits in the middle of a transaction, four processes that write to one database at the same time, four threads with one
connection and with a connection each, and a stack that grows. It displays the ones that fail, and how long the slow ones took. In Hyper-V
it takes about 30 seconds.

`sqltest large D:\` writes a file of a little more than 4 GB on a disk with room for it, reads it at the end, past 4 GB and at random places,
locks and changes it there with two handles, and deletes it again.

### Stress tests

`sqlstress` uses SQLite for a long time, from many processes and threads at once, and checks that nothing gets lost. Its databases are in
`AppData\SQLStress`. Without a command it measures the speed and runs the bank three times, the leak test and the fuzzer, each for
60 seconds, or for the number of seconds after it: `sqlstress 30`. The parts can also run alone:

| Command | What it does |
|---|---|
| `sqlstress bank <seconds> <processes> <threads> [kill] [shared] [keep]` | The bank, below. `kill` kills a worker process every few seconds, in the middle of whatever it does, and starts another one. `shared` makes two threads of each process share a connection. `keep` uses the bank that is there |
| `sqlstress verify` | Checks the bank, like after the power went out while `bank` ran, and says whether a journal was left |
| `sqlstress speed` | Transactions per second of one connection, with each `journal_mode`, and reads per second |
| `sqlstress leaks` | Opens and closes connections, statements, blobs, backups and locks hundreds of times in other processes. Afterwards SQLite must have no memory left, the heap of the process must not grow, and neither must the memory of the kernel |
| `sqlstress fuzz <seconds>` | Random statements and damaged files, in another process that must not crash |
| `sqlstress full <directory>` | Fills the disk of the directory with a database |
| `sqlstress large <directory> <MB>` | Makes a database of that size, 5 GB without one, and reads and changes it everywhere |

**The bank** is two database files: money moves between 1100 accounts, some of them in a second file that every connection attaches, so that
some transactions change both files. Every transfer also adds a row to a history and counts it for its worker, in the same transaction. So the
money is always the same, and the history has as many rows as the workers counted. Each thread of each worker process has its own connection and
does random things: transfers, transactions that read first and write later, batches of 50 transfers, savepoints that are undone, rollbacks,
deleting old history, blobs that come and go, reports that sort and group, a schema change now and then, `VACUUM`, closing and opening the
connection again, and checking the sums. Meanwhile the first process checks the sums twice a second. At the end both files must pass
`PRAGMA integrity_check`, no worker may have had an error, and no journal may be left.

**The fuzzer** builds random expressions out of literals (the largest and smallest numbers, text, blobs, dates, JSON), operators, functions,
`CAST`, `CASE`, subqueries, windows, recursion, full text search and r-trees, and also statements of random words. Errors are fine: crashing
and running forever are not. For expressions it also checks the results: every row is where `E` is true, where `NOT E` is true, or where `E`
is `NULL`, so the three counts must add up to all rows. Every few seconds it makes a database file, damages it (bytes, a block, a page of
zeros, a shorter file), and uses it: SQLite has to report the damage. The seed that it displays does the same again: `sqlstress fuzzer 60 <seed>`.

**The full disk**: SQLite must say `SQLITE_FULL`, keep everything that was committed, leave no journal, and go on once there is room again.

The results in Hyper-V with 4 CPUs and 256 MB, all without a problem:

| Test | Result |
|---|---|
| `speed` | 163 commits per second with the journal file (`DELETE`, the default), 141 with `TRUNCATE`, 163 with `PERSIST`, 574 with `MEMORY`, 598 with `OFF`. 169,277 reads per second. See [Speed](#speed) |
| `bank 240 6 3` | 18 threads for 4 minutes: 1258 transactions, 419 checks while they ran, none wrong. With one thread it does 9 transactions a second, with 18 threads 6 |
| `bank 240 6 2 kill` | 81 processes killed in the middle of their work in 4 minutes, none wrong |
| `bank 90 3 4 shared` | Two threads of each process on one connection, none wrong |
| Power | `bank 900 4 3` turned off 6 times at random moments and started again: each time the next connection undid the transaction that the journal held, the money and `integrity_check` were right, and scandisk found nothing. With the write cache, 3 more times, also after a fix of the test itself: the same |
| `leaks` | After 100 rounds SQLite has 0 bytes left, and neither the heap of the process nor the memory of the kernel grew |
| `fuzz 240` | 194,526 statements, 29,859 expressions checked, 51 damaged files, no crash |
| `full C:\` | `SQLITE_FULL` on a 64 MB disk, everything committed was there, and scandisk found nothing |

With the write cache, `sqlstress 20` passed all 60 checks, and `sqltest` all 278, in 9.5 seconds instead of 22.5.

### Speed

Each write to a disk is a command that takes about as long for 512 bytes as for 64 KB. Two things make SQLite write fewer of them:

- Pages of 64 KB: `SQLITE_DEFAULT_PAGE_SIZE` is 65536 in `SQLite.c`. `PRAGMA page_size = 4096` before the first table still makes a database
  with small pages.
- The [write cache](../Kernel/DiskCache.md) of the kernel, which puts many pieces in one command.

`sqlstress speed` in Hyper-V, at each step:

| | Pages of 4 KB, no cache | Pages of 64 KB | And the cache |
|---|---|---|---|
| Commits per second, `DELETE` | 42 | 58 | 163 |
| Commits per second, `MEMORY` | 282 | 473 | 574 |
| Reads per second, each a transaction | 4,165 | 4,145 | 169,277 |
| 16 MB in one transaction, pages of 4 KB | 2.2 MB/s | 3.2 MB/s | 14.9 MB/s |
| 16 MB in one transaction, pages of 64 KB | 28 MB/s | 35 MB/s | 84 MB/s |

So filling a database with 5 GB, as `large` does, should take about a minute instead of 45, which is still to be measured. A small change to a large database is as fast as to a small one.
The numbers change by about 30% from one run to the next.

`iostress [directory] [MB]` measures files without and with the cache, and checks everything that it reads back:

| 16 MB file on C: | Without cache | With cache |
|---|---|---|
| Write, pieces of 512 bytes | 319 KB/s | 2,333 KB/s |
| Write, pieces of 4 KB | 2,544 KB/s | 18,788 KB/s |
| Write, pieces of 64 KB | 38 MB/s | 72 MB/s |
| Write, pieces of 1 MB | 79 MB/s | 115 MB/s |
| Random writes of 4 KB | 794 / s | 3,405 / s |
| Write 4 KB and sync | 582 / s | 593 / s |
| Make a file of 4 KB | 450 / s | 2,380 / s |

## A newer version

Download the amalgamation from [sqlite.org](https://sqlite.org/download.html), and replace `Source/Common/SQLite/Original/sqlite3.c` and
`Source/Common/SQLite/sqlite3.h` with its files. A new function of C that it needs is a link error: add it to [CRuntime](CRuntime.md). Then run
`sqltest`.
