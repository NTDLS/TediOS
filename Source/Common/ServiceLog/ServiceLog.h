////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SERVICELOG_SERVICELOG_H_
#define _SERVICELOG_SERVICELOG_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The log of a process that runs in the background, like WebServ and SshServ: on its console, and in AppData\<application>\Log.txt.
        The file is written about once a second, with the lines that came meanwhile, so that nothing waits for the disk. When it
        gets too large, it becomes LogOld.txt and a new one starts.

    An application that uses it names the directory in its Build.bat: BuildApplication.bat "%~dp0" NAME ServiceLog
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LOG_BUFFER		16384	//Lines that wait to be written.
#define LOG_INTERVAL	1000	//Milliseconds
#define LOG_MAX_FILE	(1024 * 1024)

class ServiceLog {
public:
	ServiceLog(const char *sApplicationName, bool bFile);	//The directory in AppData, a text that stays.

	void Write(const char *sText, bool bShow);	//Adds the time. bShow: on the console too.
	void Flush(bool bNow);						//To the file. Without bNow, only once the interval has passed.

private:
	bool WriteFile(void);

	const char *sApplicationName;
	bool bFile;
	bool bTold;					//That the file can not be written.
	Mutex FileLock;				//For the file and Writing. Taken before Lock.
	Mutex Lock;					//For Lines.
	char Writing[LOG_BUFFER];	//On its way to the file, also after that failed.
	uint uWriting;
	char Lines[LOG_BUFFER];
	uint uUsed;
	uint uLost;					//Lines that did not fit.
	uint uFlushed;				//When, see GetTickCount().
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
