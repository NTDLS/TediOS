////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STARTUPFILE_STARTUPFILE_H_
#define _STARTUPFILE_STARTUPFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    StartupFile: reads and changes System\Startup.yaml, the applications that the shell starts when TediOS starts. The shell runs them, and the
        application Startup displays them.

            StartupFile Startup;
            char sWhy[STARTUPFILE_WHY_SIZE];
            if(!Startup.Load(sWhy))
            {
                printf("%s\n", sWhy);
            }
            for(uint uEntry = 0; uEntry < Startup.Count(); uEntry++)
            {
                const StartupEntry *pEntry = Startup.Entry(uEntry);
                ...
            }
            Startup.SetEnabled(0, false);
            Startup.Save(sWhy);

    Save() only writes the entries that were changed again: the comments, and how the others were written, stay.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"
#include "../Text/Text.h"
#include "../Text/TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STARTUPFILE_NAME		"System\\Startup.yaml"
#define STARTUPFILE_NAME_SIZE	64		//With the zero at the end.
#define STARTUPFILE_WHY_SIZE	512
#define STARTUPFILE_MAX_ENTRIES	256

class StartupEntry {
public:
	StartupEntry(void);
	~StartupEntry(void);

	bool Copy(const StartupEntry *pFrom);		//False if there is not enough memory.
	bool SetArguments(const char *sArguments);	//The same.
	const char *Arguments(void) const { return this->sArguments ? this->sArguments : ""; }
	void FillName(void);						//Without a name it gets that of the application: "Notepad" for "C:\Apps\Notepad.bxe".
	bool IsSame(const StartupEntry *pOther) const;

	char sName[STARTUPFILE_NAME_SIZE];			//What is displayed. When the file has none, it is that of the application.
	char sApplication[APPLICATION_MAX_PATH];	//A name that is in PATH, or a path. Also a batch file.
	char sDirectory[APPLICATION_MAX_PATH];		//Where it starts, "" for the one of the shell.
	bool bEnabled;
	bool bWait;									//The next one only starts when this one has exited.

private:
	friend class StartupFile;

	StartupEntry(const StartupEntry &);
	StartupEntry &operator=(const StartupEntry &);

	char *sArguments;							//Allocated, NULL for none.
	TextBuffer Comments;						//The lines before it in the file.
	TextBuffer Lines;							//Its own lines, empty when they have to be written again.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class StartupFile {
public:
	StartupFile(void);
	~StartupFile(void);

	//The file is on the disk that TediOS started from, or else on C:. The CD has one of its own, so it can start the installer. False if there is
	//	none: sOut is the first of these then. It must have room for APPLICATION_MAX_PATH characters.
	static bool FindFile(char *sOut);

	//False if it can not be read, or has a mistake: then sWhy says which one, and there are no entries. It is right to have no file.
	bool Load(char *sWhy);
	bool Save(char *sWhy);						//False: sWhy says why, and the file is still as it was.
	bool Changed(void) const;					//The file is another one than at the last Load() or Save().
	const char *Path(void) const { return this->sPath; }

	const char *SearchPath(void) const { return this->SearchText.Text(); }	//Directories to put before those of PATH, with ";". "" for none.
	uint Count(void) const { return this->uCount; }
	const StartupEntry *Entry(uint uIndex) const { return this->pEntries[uIndex]; }

	//They change it in memory. False if there is not enough of that, or there are too many entries.
	bool Add(const StartupEntry *pEntry);		//At the end.
	bool Set(uint uIndex, const StartupEntry *pEntry);
	void SetEnabled(uint uIndex, bool bEnabled);
	void Remove(uint uIndex);
	void Swap(uint uIndex, uint uOther);

private:
	StartupFile(const StartupFile &);
	StartupFile &operator=(const StartupFile &);

	void Clear(void);
	void Remember(void);						//When the file was changed.
	bool ReadText(TextBuffer *pOut, char *sWhy);
	bool Parse(const char *sText, char *sWhy);
	void Split(const char *sText);
	void MakeText(TextBuffer *pOut, bool bAll) const;
	bool IsRight(const TextBuffer *pText) const;

	char sPath[APPLICATION_MAX_PATH];
	StartupEntry *pEntries[STARTUPFILE_MAX_ENTRIES];
	uint uCount;
	TextBuffer SearchText;
	TextBuffer Head;							//The lines before the first entry, with "startup:".
	TextBuffer Tail;							//Those after the last one.
	ui64 uFileSize;
	SYSFILETIME FileTime;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
