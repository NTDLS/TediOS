////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_OUTPUT_H_
#define _GIT_OUTPUT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What is printed. Text in a repository is UTF-8 and comes from anyone: it is converted for the screen, and control characters are taken out.
    With a pager, like for a log, it waits at the end of each screen.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitCommon.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Output {
	void StartPager(void);			//Nothing if the user does not want one.
	void DisablePager(void);
	bool Stopped(void);				//The user has seen enough, or pressed Ctrl+C: go on to the end without printing.

	void SetColor(uint uColor);		//BLACK is the color that there was at the start.
	void Print(const char *sFormat, ...);	//At most 2047 characters, without conversion.
	void PrintText(const char *pText, uint uLength);	//UTF-8.
	void PrintText(const char *sText);
}

//One line that displays how far something is.
class Progress {
public:
	Progress(void);
	void SetQuiet(bool bValue) { this->bQuiet = bValue || IsOutputPiped(); }
	void Start(const char *sTitle);
	void Update(uint uDone, uint uTotal);
	void UpdateBytes(ui64 uBytes);
	void Finish(void);				//Leaves the last one there. Nothing if it was never displayed.

private:
	void Show(const char *sText);

	const char *sTitle;
	bool bQuiet;
	bool bShown;
	uint uLastTime;
	char sLast[128];				//What was not displayed yet, because it was too soon.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
