////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILESERV_PROTOCOL_H_
#define _FILESERV_PROTOCOL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The messages of FILESERV, see Documentation/Protocols/FileServ-Protocol.md. FileTransfer, the application for Windows, has the same
        numbers in Protocol.cs: change both.

    Every request gets one answer with its id: MSG_OK with what was asked, or MSG_ERROR with a uint code (SFSERROR_*
        or FSERROR_*) and a string. Paths are complete, like "C:\Folder\File.txt".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILESERV_VERSION		2	//2: sizes of files and disks have 64 bits.
#define FILESERV_PORT			2424
#define FILESERV_MAX_CLIENTS	8
#define FILESERV_MAX_READ		65536	//The most that one MSG_READ returns.
#define FILESERV_MAX_FILES		4		//Files open at once, for each client. The disks allow 16 in all.
#define FILESERV_PATH_SIZE		512
#define FILESERV_PASSWORD_SIZE	64
#define FILESERV_IDLE_TIME		(15 * 60 * 1000)	//A client that sends nothing for this long is closed.

enum FILESERVMESSAGE {
	MSG_HELLO = 1,			//uint version, string client name -> uint version, string server name, bool password, bytes[20] challenge
	MSG_LOGIN,				//bytes[20] answer, see PacketAuth -> nothing
	MSG_DISKS,				//-> uint count, each: byte letter, byte DISKTYPE_*, bool read-only, ui64 capacity, ui64 free
	MSG_LIST,				//string directory -> uint count, each an entry
	MSG_INFO,				//string path -> an entry
	MSG_CREATE_DIRECTORY,	//string path -> nothing
	MSG_DELETE,				//string path -> nothing. A directory with everything in it.
	MSG_MOVE,				//string from, string to -> nothing. Also to another disk, and to rename.
	MSG_COPY,				//string from, string to -> nothing. A directory with everything in it. "to" must not exist.
	MSG_OPEN_READ,			//string path -> uint handle, ui64 size
	MSG_READ,				//uint handle, uint most bytes -> block of bytes, empty at the end
	MSG_OPEN_WRITE,			//string path, bool replace -> uint handle. Written to a new file, see MSG_CLOSE.
	MSG_WRITE,				//uint handle, block of bytes -> nothing
	MSG_CLOSE,				//uint handle, bool keep -> nothing. A written file replaces the old one only with keep.
	MSG_HASH,				//string path -> bytes[20], the SHA1 of the file
	MSG_SYSTEM				//-> uint version, string ip, uint cpus, uint memory, uint memory used, uint uptime ms, uint clients
};

#define MSG_OK					0x8000
#define MSG_ERROR				0x8001

//An entry: string name, uint FILEATTRIB_*, ui64 size, 8 bytes created, 8 bytes modified (SYSFILETIME: ushort year,
//	then month, day, hour, minute, second and a 0).

//Errors besides SFSERROR_*.
#define FSERROR_LOGIN			100		//Log in first.
#define FSERROR_WRONG_PASSWORD	101
#define FSERROR_BAD_REQUEST		102		//Missing or wrong values, or a path that is not complete.
#define FSERROR_UNKNOWN_MESSAGE	103
#define FSERROR_BAD_HANDLE		104
#define FSERROR_TOO_MANY_FILES	105		//FILESERV_MAX_FILES are open.
#define FSERROR_NO_MEMORY		106

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
