////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILEJOB_H_
#define _FILETOOLS_FILEJOB_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Work on files that can take long. It runs in a thread, so that the other forms of the application go on, like the taskbar of Desktop.
        When it is not done quickly, a form displays how far it is, with a button to cancel it:

            static void Work(FileJob *pJob, void *pArgument)
            {
                pJob->SetWhat("Copying");
                ...
                if(!pJob->Progress(sName, uDone, uTotal)) return;	//Canceled.
            }

            if(FileJob::Run(this, "Copy", Work, &Arguments)) ...

    The work must not use controls or display message boxes: ask before it, and call Fail() with what went wrong.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class FileJob;
typedef void (*FILEWORK)(FileJob *pJob, void *pArgument);

class FileJob : public Form {
public:
	//Returns when the work has ended. Displays its error. False if it failed or was canceled.
	static bool Run(Form *pOwner, const char *sCaption, FILEWORK pWork, void *pArgument, bool *pCanceled = NULL);

	//For the work:
	void SetWhat(const char *sWhat);	//"Copying"
	bool Progress(const char *sName, ui64 uDone, ui64 uTotal);	//False when the user canceled it.
	bool Canceled(void) { return this->uCancel != 0; }
	void Fail(const char *sText);		//Only the first one counts.
	void Fail(const FILEOPERATION *pOperation);		//Nothing if it was canceled.
	static bool OnFile(FILEOPERATION *pOperation);	//For FILEOPERATION.OnProgress, with the job as pUserData.

private:
	FileJob(const char *sCaption);
	virtual ~FileJob(void);
	virtual bool OnClosing(void);

	static int Thread(void *pArgument);
	void OnTimer(Component *pSender);
	void OnCancel(Component *pSender);
	void Update(void);

	FILEWORK pWork;
	void *pArgument;
	Event Done;
	volatile uint uCancel;
	bool bEnding;					//The form can close.

	Mutex Lock;						//For what the thread says:
	char sWhat[32];
	char sName[FILE_MAX_NAME];
	uint uPercent;
	char *sError;					//NULL if there is none.

	Label What;
	Label Name;
	ProgressBar Bar;
	Button Cancel;
	Timer Clock;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
