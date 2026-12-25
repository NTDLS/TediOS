# The cache of the disks

What was read from a disk stays in memory, so that it is there at once the next time: a compiler reads the same headers for each file. With this, TediOS compiles
five times faster.

Each write to a disk is a command that takes about as long for 512 bytes as for 64 KB. So the kernel keeps what is written to a disk in memory
for a while, and writes many pieces in one command later. The code is
`Source/Apps/Kernel/Source/FileSystems/DiskCache.cpp`, below `SimpleFileSystem::ReadSectors` and `WriteSectors`, which all disk I/O of the
file system goes through.

## When it writes

What was written stays in the cache until one of these happens:

| When | What it writes |
|---|---|
| `SYS_FILE_SYNC` or `SYS_SFS_SYNC`, [`File::Sync()`](../API/Files.md) or `FileSystem::Sync()` | Everything of that disk. SQLite calls it at the end of each transaction |
| A piece waited `flushAfter` | The pieces that waited that long. A kernel thread looks 4 times a second |
| The cache is full of what was not written yet | Everything |
| `iocache /off`, `/reload`, or `SYS_SFS_SETCACHE` | Everything |
| A disk is unmounted, formatted, or zeroed with `SYS_ATA_ZEROSECTORS` | Everything of that disk, first |
| TediOS turns off or restarts | Everything, after the file system was locked |

It writes in the order in which the pieces were first changed, so the blocks of a file go to the disk before the map and the directory entry
that point to them, as the file system wrote them. Pieces that are next to each other on the disk go in one command of up to 128 KB.

When the cache is full, the half that was used the longest ago goes. Its memory grows as it is needed.

Reads and writes of 256 KB or more go to the disk at once: they are fast already, and would only push everything else out of the cache. The boot disk
(it is in memory), disks without a letter (they are being formatted or repaired), read-only disks and the disks in `exclude` are never cached.

## What can be lost

When the power goes out, or the system crashes, what was written in the last `flushAfter` seconds and not synced is lost. Files can then
have their old contents, or zeros, in the last places that were written. What an application synced is on the disk. SQLite syncs, so a
committed transaction is never lost, and the journal puts back one that was not finished. Run `scandisk` after a crash, as before.

## System\IOCache.yaml

Read when TediOS starts, and by `iocache /reload`. Without the file, the cache is on with an automatic size and 2 seconds. With an error in it, the
defaults are used, and the error is displayed while the system starts. `Common/IOCacheSettings.cpp` reads it, for the kernel and `iocache`.

```yaml
enabled: true       # false: everything goes to the disk at once
size: auto          # MB of memory, 1 to 1024. auto: 1/16 of the memory of the system, from 16 to 512 MB
flushAfter: 2       # seconds, also like 0.5. 0: only on a sync or a full cache
exclude: [D:, E:]   # drive letters that are never cached
```

## iocache

| Command | What it does |
|---|---|
| `iocache` | Displays the settings, and how much was written to it, by it, and read from it since TediOS started |
| `iocache /reload` | Uses `C:\System\IOCache.yaml` again |
| `iocache /on`, `iocache /off` | Until the system restarts |
| `iocache /sync [drive]` | Writes what it has now |

## The names in directories

`SimpleFileSystem` also remembers where it found the last 4096 names, and which names a directory does not have (`SFSKNOWNNAME`). Without it, each search goes through the
whole directory: a compiler looks for a header in one directory after the other, and most of them do not have it. An entry is read again before it is used,
because the file can have been deleted. A new name replaces what was known about it, and when a directory is deleted, or a disk is repaired, everything of the disk is forgotten.

## For applications

| Call | What it does |
|---|---|
| `File::Sync()`, `SYS_FILE_SYNC` | Returns when what was written to the disk of the file is on it. It writes the whole disk: keeping track of what belongs to which file would cost more than it saves |
| `FileSystem::Sync(sPath)`, `SYS_SFS_SYNC` | The same for the disk of a path, or all disks with NULL |
| `FileSystem::GetCache()`, `SYS_SFS_GETCACHE` | A `SYSIOCACHEINFO`: the `SYSIOCACHESETTINGS` and the counters |
| `FileSystem::SetCache()`, `SYS_SFS_SETCACHE` | Changes the settings until the system restarts |

`iostress` measures the speed of files without and with the cache, see [the results](../Libraries/SQLite.md#speed).
