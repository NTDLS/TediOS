////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_CONSOLE_H_
#define _API_CONSOLE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The screen in text mode.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Video_Snapshot {
	SYSSCREENINFO Info;
	byte *pPage;
} VIDEOSNAPSHOT, *LPVIDEOSNAPSHOT;

//The text screen of the console of the process. Text can also be written with printf().
namespace Console {
	void PutCh(uchar c, bool bScroll = true);
	void PutS(const char *sText);
	void Clear(void);

	void SetColor(uchar uForeColor, uchar uBackColor);
	ushort GetAttributes(void); //Both colors in one value.
	void SetAttributes(ushort uAttributes);

	void GetXY(ushort *uX, ushort *uY);
	void GotoXY(ushort uX, ushort uY);
	void ShowCursor(void);
	void HideCursor(void);

	ushort Width(void);
	ushort Height(void);

	void ClearLine(ushort uX, ushort uY, ushort uLength);
	void FillLine(ushort uX, ushort uY, uchar cChar, ushort uLength);

	//Everything on the screen, to display it again later.
	VIDEOSNAPSHOT *TakeSnapshot(void);
	void RestoreSnapshot(VIDEOSNAPSHOT *pVS);
	void DeleteSnapshot(VIDEOSNAPSHOT *pVS);
	void RestoreAndDeleteSnapshot(VIDEOSNAPSHOT *pVS);
};

void printf(ushort uX, ushort uY, const char *fmt, ...) __attribute__((format(printf, 3, 4))); //At a position on the screen. printf() itself is in "Common/sprintf.H".

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
