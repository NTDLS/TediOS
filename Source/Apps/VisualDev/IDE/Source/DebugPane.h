////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_DEBUGPANE_H_
#define _VISUALDEV_DEBUGPANE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    DebugPane: what can be seen of an application that has stopped, in tabs: the variables of the function, expressions that the user has typed, the
        functions that called each other, and the threads.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Forms/TabStrip.h"
#include "ValueList.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum DEBUGTAB {
	DEBUGTAB_VARIABLES = 0,
	DEBUGTAB_WATCH,
	DEBUGTAB_CALLS,
	DEBUGTAB_THREADS,
	DEBUGTAB_COUNT
};

class DebugPane : public Control {
public:
	DebugPane(Debugger *pTarget);

	void Show(DEBUGTAB eTab) { this->Tabs.SetSelectedIndex(eTab); }
	void ShowThread(uint uThread);		//Everything about it, at the function with source where it is.
	void ShowFrame(uint uFrame);
	void ShowRunning(void);				//The values stay, but in gray.
	void Forget(void);					//Nothing is debugged any more.
	const STACKFRAME *Frame(void);		//The one that is displayed, NULL if there is none.
	uint FrameIndex(void) const { return this->uFrame; }
	void Refresh(void);					//The values, after one was changed.

	const List<String> &Watches(void) const { return this->Expressions; }
	void SetWatches(const List<String> &Expressions);
	void AddWatch(const String &Expression);
	EditTarget *Editor(void);			//The box in which a value or an expression is typed now, NULL if there is none.

	EventHandler FrameChosen;			//The user wants to see Frame().

protected:
	virtual void OnResize(void);

private:
	void ShowThreads(void);
	void ShowWatches(void);
	void OnTab(Component *pSender);
	void OnValueChanged(Component *pSender);
	void ReplaceWatch(int iRow, const String &New);
	void OnWatchName(Component *pSender);
	void OnWatchRemoved(Component *pSender);
	void OnCall(Component *pSender);
	void OnThread(Component *pSender);

	Debugger *pTarget;
	List<STACKFRAME> Stack;
	uint uFrame;
	uint uThread;						//The one that is displayed.
	List<String> Expressions;

	TabStrip Tabs;
	Control *pPages[DEBUGTAB_COUNT];
	ValueList Variables;
	ValueList Watch;
	TreeList Calls;
	TreeList Threads;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
