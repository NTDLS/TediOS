////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_DISKPROPERTIESFORM_H_
#define _FILETOOLS_DISKPROPERTIESFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What there is to know about a disk: how full it is, its file system, what is on it, and the drive itself.

        DiskPropertiesForm::Show(this, 'C');

    Counting the files and looking at every block takes a while on a large disk, so a thread does that. The form displays how far it is, and can be
        closed meanwhile.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct DISKFACTS;

//Two parts of a circle, and what they are.
class UsageChart : public Control {
public:
	UsageChart(void);
	void SetUsage(ui64 uUsed, ui64 uCapacity);

protected:
	virtual void OnPaint(Painter *pPainter);

private:
	void PaintLegend(Painter *pPainter, int iY, uint uColor, const char *sName, ui64 uBytes);

	ui64 uUsed;
	ui64 uCapacity;
};

class DiskPropertiesForm : public Form {
public:
	static void Show(Form *pOwner, char cLetter);	//Returns when the user closes it.

private:
	DiskPropertiesForm(const SYSDISKINFO *pDisk);
	virtual ~DiskPropertiesForm(void);

	void AddDrive(void);							//What the drive says about itself.
	void Set(const char *sName, const char *sValue);	//Changes the row with this name, or adds it.
	void SetCount(const char *sName, ui64 uCount, const char *sEnd = "");
	void SetBytes(const char *sName, ui64 uBytes);
	void Update(void);								//What the thread knows by now.
	void OnTimer(Component *pSender);
	void OnClose(Component *pSender);

	SYSDISKINFO Disk;
	DISKFACTS *pFacts;								//NULL when nothing is counted.
	UsageChart Usage;
	ListView Facts;
	Button CloseButton;
	Timer Clock;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
