////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_LOADER_H_
#define _BROWSER_LOADER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Loader: gets pages, styles and pictures with a few threads, so that the window stays usable. The form adds jobs and
        takes the ones that are done, from its timer. Pictures are also unpacked by the threads.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Imaging/Image.h"
#include "Http.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LOADER_THREADS		4

#define LOAD_PAGE			0
#define LOAD_STYLE			1
#define LOAD_IMAGE			2

struct LOADJOB {
	uint uKind;				//LOAD_*
	uint uIndex;			//For the form: which picture or style.
	char sUrl[URL_MAX];
	char *sPost;			//NULL for GET.
	bool bLocal;			//It may be a file.
	HTTPPROGRESS Progress;
	HttpResponse Response;
	Image *pImage;			//Of LOAD_IMAGE, NULL if it is not a picture that can be displayed. The form takes it.

	uint uState;			//For the loader.
	LOADJOB *pNext;
};

class Loader {

public:
	Loader(void);

	bool Start(void);			//The threads.
	LOADJOB *Add(uint uKind, const char *sUrl, const char *sPost, bool bLocal, uint uIndex);	//NULL without memory.
	LOADJOB *TakeDone(void);	//One that is done, NULL if there is none. Free it with Free().
	void CancelAll(void);		//They will not come out of TakeDone().
	uint Pending(void);			//How many are waiting or running.
	uint Received(void);		//Bytes of those that are running.
	static void Free(LOADJOB *pJob);

private:
	static int ThreadMain(void *pArgument);
	void Work(void);
	static void Run(LOADJOB *pJob);

	Mutex Lock;				//The list and the states.
	Event HasWork;
	LOADJOB *pFirst;		//In the order they were added.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
