////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBLOG_H_
#define _WEBSERV_WEBLOG_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The log of the web server: on its console, and in AppData\WebServ\Log.txt. The file is written about once a second, with
        the lines that came meanwhile, so that a request does not wait for the disk. When it gets too large, it becomes
        LogOld.txt and a new one starts.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Program/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LOG_BUFFER		16384	//Lines that wait to be written.
#define LOG_INTERVAL	1000	//Milliseconds
#define LOG_MAX_FILE	(1024 * 1024)

class WebLog {
public:
	WebLog(bool bFile);

	void Write(const char *sText, bool bShow);	//Adds the time. bShow: on the console too.
	void Flush(bool bNow);						//To the file. Without bNow, only once the interval has passed.

private:
	bool WriteFile(void);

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
