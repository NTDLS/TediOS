////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ZIP_ZIPREADER_H_
#define _ZIP_ZIPREADER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ZipReader: lists and extracts the files in a zip file.

        ZipReader Zip;
        ZIPENTRY Entry;
        if(Zip.Open("C:\\Backup.zip") != ZIP_OK) ... Zip.ErrorText()
        for(uint uIndex = 0; uIndex < Zip.Count(); uIndex++)
        {
            Zip.GetEntry(uIndex, &Entry);
            if(Zip.Extract(uIndex, "C:\\Restore") != ZIP_OK) ...
        }

    A zip file can come from anywhere, so nothing in it is trusted: a name can not lead out of the directory, and a file never gets
        larger than the zip file says. A file is only put in place when all of it was read and its checksum matches: until then a
        file with that name stays as it was.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Zip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Zip_Entry {
	char sName[ZIP_MAX_NAME];	//Like "Docs\Notes.txt". Cut off if it is longer.
	bool bDirectory;
	bool bValidName;			//False if it can not be extracted, because of its name.
	bool bPassword;
	bool bSupported;
	uint uSize;
	uint uPackedSize;
	uint uCrc;
	SYSFILETIME Modified;		//uMonth is 0 if there is none.
} ZIPENTRY;

class ZipReader : public ZipError {
public:
	ZipReader(void);
	~ZipReader(void);

	uint Open(const char *sPath);	//ZIP_*. The path must be complete.
	void Close(void);
	uint Count(void);				//Files and directories. Not every directory has to be in it.
	bool GetEntry(uint uIndex, ZIPENTRY *pOut);

	//The path that Extract() uses. False if the name is not valid, or the path gets too long.
	bool GetTarget(const ZIPENTRY *pEntry, const char *sDirectory, char *sOut);

	//Extracts it into sDirectory, with the directories in its name, and replaces a file that is there. With NULL it only tests it.
	uint Extract(uint uIndex, const char *sDirectory, ZIPPROGRESS Progress = NULL, void *pUser = NULL);

private:
	//Not copied: two objects would close the same file.
	ZipReader(const ZipReader &);
	ZipReader &operator=(const ZipReader &);

	uint ReadAt(uint uPosition, void *pTo, uint uBytes);
	uint ReadDirectory(uint uFileSize);
	uint Unpack(uint uIndex, const ZIPENTRY *pEntry, File *pTarget, ZIPPROGRESS Progress, void *pUser);
	uint MakeDirectories(char *sPath);

	File Input;
	byte *pDirectory;
	uint *pOffsets;		//Where each entry is in pDirectory.
	uint uCount;
	uint uStart;		//Offsets in the zip file count from here: an application can be in front, which extracts it.
	uint uDataEnd;		//Where the directory starts, all files are before it.
	byte *pIn;
	byte *pOut;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
