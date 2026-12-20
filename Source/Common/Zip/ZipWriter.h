////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ZIP_ZIPWRITER_H_
#define _ZIP_ZIPWRITER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ZipWriter: makes a zip file.

        ZipWriter Zip;
        if(Zip.Create("C:\\Backup.zip") != ZIP_OK
            || Zip.Add("C:\\Docs") != ZIP_OK
            || Zip.Finish() != ZIP_OK) ... Zip.ErrorText()

    Until Finish() everything goes to a temporary file in the same directory. Without it, or after an error, that is deleted and a file
        that was there already stays as it was.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Zip.h"
#include "ZipFormat.h"

struct z_stream_s;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ZipWriter : public ZipError {
public:
	ZipWriter(void);
	~ZipWriter(void);

	uint Create(const char *sPath);	//ZIP_*. The path must be complete. Finish() replaces a file that is there.

	//Adds a file, or a directory with everything in it: "C:\Docs" becomes the directory "Docs". Of a whole disk, "C:\", what is in it.
	//	The path must be complete. The zip file itself is left out. After an error nothing more can be added.
	uint Add(const char *sPath, ZIPPROGRESS Progress = NULL, void *pUser = NULL);
	uint Finish(void);

	uint Count(void);		//Files, without the directories.
	uint Size(void);		//Of the zip file until now.

private:
	//Not copied: two objects would use the same file.
	ZipWriter(const ZipWriter &);
	ZipWriter &operator=(const ZipWriter &);

	uint Stop(uint uError);
	bool HasName(const char *sName);
	uint Write(const void *pData, uint uBytes);
	uint Flush(void);
	uint AddEntry(const char *sName, ZIPDIRECTORYENTRY *pEntry);
	uint AddDirectory(const char *sName, const SYSFILETIME *pTime);
	uint AddFile(const char *sPath, const char *sName, const SYSFILEINFO *pInfo, ZIPPROGRESS Progress, void *pUser);
	uint AddTree(uint uPathLength, uint uNameStart, ZIPPROGRESS Progress, void *pUser);

	File Output;
	char sTarget[APPLICATION_MAX_PATH];
	char sTemporary[APPLICATION_MAX_PATH];	//Empty if there is none.
	char sCurrent[APPLICATION_MAX_PATH];	//The path that is added.
	uint uPosition;						//The size of the file, with what is in pOut.
	byte *pDirectory;					//The entries until now.
	uint uDirectorySize;
	uint uDirectoryRoom;
	uint uEntries;
	uint uFiles;
	byte *pIn;
	byte *pOut;							//What is not written yet. Writing the small headers of each file is slow.
	uint uPending;						//Bytes in it.
	struct z_stream_s *pStream;			//Used again for each file, it needs a lot of memory.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
