////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_OUTPUTPANE_H_
#define _VISUALDEV_OUTPUTPANE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    OutputPane: the tabs at the bottom, with what the compiler says, what the application prints, and what was found. A line in it can have a place
        in a file, like "Source\Main.cpp:12:5: error: ...": LineActivated is raised when it is double clicked, or for Enter.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Forms/TabStrip.h"
#include "../../../../Common/Scintilla/ScintillaEditor.h"
#include "../../../ApplicationBuilder/Source/Strings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum OUTPUTTAB {
	OUTPUT_BUILD = 0,
	OUTPUT_DEBUG,
	OUTPUT_FIND,
	OUTPUT_COUNT
};

//A place in a file that a line of the output is about.
typedef struct _tag_Output_Place {
	String Path;		//As it is in the line.
	int iLine;			//From 1.
	int iColumn;		//From 1, 0 if it does not say.
	bool bError;
	bool bWarning;
} OUTPUTPLACE;

class OutputView : public ScintillaEditor {
public:
	OutputView(void);

	void ClearText(void);
	void Append(const char *sText);		//At the end, and scrolls there.
	void SetColors(bool bColors) { this->bColors = bColors; }	//For the lines with errors, warnings and titles.

	EventHandler LineActivated;

protected:
	virtual void OnDoubleClick(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void ColorLines(int iFirst);		//From this line to the end.

	bool bColors;
};

class OutputPane : public Control {
public:
	OutputPane(void);

	void Show(OUTPUTTAB eTab);
	OUTPUTTAB Current(void) { return (OUTPUTTAB)this->Tabs.SelectedIndex(); }
	OutputView *View(OUTPUTTAB eTab) { return &this->Views[eTab]; }
	void ClearText(OUTPUTTAB eTab) { this->Views[eTab].ClearText(); }
	void Append(OUTPUTTAB eTab, const char *sText) { this->Views[eTab].Append(sText); }
	String Line(OUTPUTTAB eTab, int iLine);
	int LineCount(OUTPUTTAB eTab) { return this->Views[eTab].LineCount(); }
	void SelectLine(OUTPUTTAB eTab, int iLine);

	static bool FindPlace(const String &Line, OUTPUTPLACE *pOut);	//False if it has none.

	EventHandler LineActivated;		//The cursor of the current view is in the line.

protected:
	virtual void OnResize(void);

private:
	void OnTab(Component *pSender);
	void OnActivated(Component *pSender) { this->LineActivated.Raise(this); }

	TabStrip Tabs;
	OutputView Views[OUTPUT_COUNT];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
