////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ZIP_ZIP_H_
#define _ZIP_ZIP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads and writes zip files, the kind that Windows and every other zip application has. An application that uses this names the
        directories Zip and Zlib in its Build.bat.

    ZipReader lists and extracts what is in one, ZipWriter makes a new one. Files go through in pieces, so they can be larger
        than the memory. Both compress with deflate, through zlib. Not supported: passwords, zip files of 4 GB or more (Zip64), and
        compression methods that are rare, like LZMA.

    Names in a zip file use "/" between directories. Here they always have "\", like "Docs\Notes.txt".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ZIP_OK				0
#define ZIP_FILE_ERROR		1	//A file or directory could not be read or written.
#define ZIP_NOT_ZIP			2	//The file is not a zip file, or its end is missing.
#define ZIP_DAMAGED			3	//The contents are not valid, or do not match their checksum.
#define ZIP_NOT_SUPPORTED	4
#define ZIP_PASSWORD		5
#define ZIP_BAD_NAME		6	//A name that a disk can not have, or that leads out of the directory.
#define ZIP_DUPLICATE		7	//It would get two files with the same name.
#define ZIP_TOO_LARGE		8
#define ZIP_NO_MEMORY		9
#define ZIP_CANCELLED		10	//ZIPPROGRESS returned false.

#define ZIP_MAX_NAME		APPLICATION_MAX_PATH

//Called at the start of each file with uDone = 0, and after each piece of it. Return false to stop.
typedef bool (*ZIPPROGRESS)(void *pUser, const char *sName, uint uDone, uint uTotal);

const char *ZipErrorText(uint uError);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Remembers why something failed. It has to ask the disk for the reason at once: closing and deleting files changes it.
class ZipError {
public:
	ZipError(void);
	const char *ErrorText(void);	//Why the last call failed.

protected:
	uint Fail(uint uError);			//Returns uError.

private:
	const char *sError;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
