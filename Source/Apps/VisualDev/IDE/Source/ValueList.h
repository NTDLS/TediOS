////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_VALUELIST_H_
#define _VISUALDEV_VALUELIST_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ValueList: variables or expressions of the debugged application, with their values. What is in an object, or what a pointer points to, opens below it.
        A value that has changed since the last time is red. The user can type another value.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Forms/TreeList.h"
#include "../../Debugger/Debugger.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ValueList : public TreeList {
public:
	ValueList(void);
	virtual ~ValueList(void);

	//The function to look at, which has to stay there. NULL when nothing is stopped: then the values stay, but in gray, and nothing can be opened.
	void SetFrame(Debugger *pTarget, const STACKFRAME *pFrame);
	void ShowLocals(void);
	//bEmpty: a row at the end to type another one. Without a frame they have no values.
	void ShowExpressions(const List<String> &Expressions, bool bEmpty, bool bChange = false);
	void Forget(void);					//Removes everything, also what was open.
	String SelectedExpression(void);	//Of the selected row. Empty if it has none.

	EventHandler ValueChanged;			//The user has typed another value.
	EventHandler NameChanged;			//The user has typed another expression, see EditedRow().
	EventHandler RemovePressed;			//Delete, with a row selected.

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void Remember(void);				//What is displayed now.
	void Fill(const List<DEBUGVALUE> &Values);
	int AddValue(int iBefore, int iLevel, const DEBUGVALUE &Value);
	void ShowAgain(int iRow);			//Opens what was open.
	void ClearRows(void);
	static String KeyOf(const DEBUGVALUE &Value);
	void OnToggled(Component *pSender);
	void OnEdited(Component *pSender);

	Debugger *pTarget;
	const STACKFRAME *pFrame;
	StringSet *pBefore;					//The values that were displayed, by the expressions.
	List<String> Texts;
	StringSet *pOpen;					//The expressions that were open.
	String Function;					//In which that was.
	bool bFilling;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
