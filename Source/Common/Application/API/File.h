////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FILE_H_
#define _API_FILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A file that is open for reading or writing. See "Common/SysCall.H" for the modes and results.
    An object closes what it holds when it is destroyed, or when the process exits. Make them on the stack, with new,
        or as members, not as globals: a process runs no constructors or destructors of globals.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class File {
public:
	File(void);
	File(const char *sPath, uint uMode);	//Use IsOpen() to see if it worked.
	~File(void);

	bool Open(const char *sPath, uint uMode); //Closes the file that was open. Paths must be complete, like "C:\Folder\File.txt".
	void Close(void);
	bool IsOpen(void);

	uint Read(void *pOut, uint uBytes);			//The bytes read, 0 at the end, or FILE_ERROR.
	uint Write(const void *pIn, uint uBytes);	//The bytes written, or FILE_ERROR.
	bool Seek(uint uPosition);
	bool SetSize(uint uSize);					//Makes it smaller, what is after it is gone. Needs FILE_WRITE.
	uint Size(void);							//Now, also when another handle of a FILE_SHARED file changed it. FILE_ERROR if it is not open.
	//Locks bytes, see SYS_FILE_LOCK: FILE_LOCK_SHARED, FILE_LOCK_EXCLUSIVE, or FILE_LOCK_NONE to unlock. Never waits: false with
	//	SFSERROR_LOCKED when another handle has a lock there.
	bool Lock(uint uStart, uint uLength, uint uMode);

private:
	//Not copied: two objects would close the same handle.
	File(const File &);
	File &operator=(const File &);

	uint uHandle; //0 when closed.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
