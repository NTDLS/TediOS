////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_SCINTILLAEDITOR_CPP_
#define _SCINTILLA_SCINTILLAEDITOR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <new>

#include "../STDLib.H"
#include "../sprintf.H"
#include "ScintillaEditor.h"
#include "Bridge.h"
#include "Languages.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BORDER			1
#define TAB_SIZE		4
#define TEXT_MARGIN		4		//Pixels between the left edge or the line numbers and the text.
#define MIN_DIGITS		3		//Room for the line numbers.
#define MARK_MARGIN		0		//The margins of Scintilla, from the left.
#define NUMBER_MARGIN	1
#define MARKS_WIDTH		18
#define MARK_LINE		LINEMARK_COUNT	//The first of the marks that color a line, one for each of gLineMarks.
#define MAX_INDENT		256		//Of a new line, in bytes.
#define CURSOR_WIDTH	2

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The marks, in the order of LINEMARK_*. The later ones are drawn over the others.

static const struct {
	int iSymbol;
	uint uColor;
} gMarks[LINEMARK_COUNT] = {
	{ SC_MARK_BOOKMARK, COLOR_MARK_BOOKMARK },
	{ SC_MARK_LEFTRECT, COLOR_MARK_WARNING },
	{ SC_MARK_LEFTRECT, COLOR_MARK_ERROR },
	{ SC_MARK_CIRCLE, COLOR_MARK_BREAKPOINT },
	{ SC_MARK_ARROW, COLOR_MARK_CALLER },
	{ SC_MARK_ARROW, COLOR_MARK_CURRENT }
};

//Those that also give the line a color.
static const struct {
	uint uMark;
	uint uColor;
} gLineMarks[] = {
	{ LINEMARK_CALLER, COLOR_CALLER_LINE },
	{ LINEMARK_CURRENT, COLOR_STOPPED_LINE }
};
#define LINE_MARKS		(int)(sizeof(gLineMarks) / sizeof(gLineMarks[0]))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The call tip and the list are on top of all other controls of the form, and never get the focus:

class TipPane : public Control, public PaneHost {
public:
	TipPane(EditorEngine *pEngine) { this->pEngine = pEngine; }

	virtual Rect Area(void) { return Rect(this->FormX(), this->FormY(), this->Width(), this->Height()); }
	virtual void SetArea(const Rect &rArea);
	virtual void Display(bool bShow);
	virtual void Refresh(const Rect *pArea);

	Control *pEditor;

protected:
	virtual void OnPaint(Painter *pPainter) { this->pEngine->PaintTip(pPainter); }
	virtual void OnMouseDown(const MOUSEEVENT *pMouse) { this->pEngine->ClickTip(pMouse->iX, pMouse->iY); }

private:
	EditorEngine *pEngine;
};

class ListPane : public ListBox, public ListHost {
public:
	ListPane(EditorEngine *pEngine);

	virtual Rect Area(void) { return Rect(this->FormX(), this->FormY(), this->Width(), this->Height()); }
	virtual void SetArea(const Rect &rArea);
	virtual void Display(bool bShow);
	virtual void Refresh(const Rect *pArea) { this->Invalidate(); }
	virtual void ClearItems(void) { this->Clear(); }
	virtual void AddItem(const char *sText) { ListBox::Add(sText); }
	virtual int ItemCount(void) { return this->Count(); }
	virtual const char *Item(int iIndex) { return this->ItemText(iIndex); }
	virtual void SelectItem(int iIndex);
	virtual int SelectedItem(void) { return this->SelectedIndex(); }
	virtual int ItemHeight(void) { return this->RowHeight(); }

	Control *pEditor;

private:
	void OnSelected(Component *pSender) { this->pEngine->ListChanged(false); }
	void OnActivated(Component *pSender) { this->pEngine->ListChanged(true); }

	EditorEngine *pEngine;
};

//The editor, for the engine.
class ControlHost : public EditorHost {
public:
	ControlHost(ScintillaEditor *pEditor);
	~ControlHost(void);

	virtual Rect Area(void);
	virtual void SetArea(const Rect &rArea) { }
	virtual void Display(bool bShow) { }
	virtual void Refresh(const Rect *pArea);
	virtual Rect FormArea(void);
	virtual PaneHost *Tip(void);
	virtual ListHost *List(void);
	virtual void TakeFocus(void) { this->pEditor->Focus(); }
	virtual bool SetBars(int iLines, int iLinePage, int iWidth, int iWidthPage);
	virtual void MoveBars(int iTopLine, int iLeft);
	virtual void Notify(const void *pNotification);
	virtual void Settled(void) { this->pEditor->Settled(); }

private:
	ScintillaEditor *pEditor;
	TipPane *pTip;
	ListPane *pList;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts the pane on the form of the editor, or takes it off.
static void DisplayPane(Control *pPane, Control *pEditor, bool bShow)
{
	Form *pForm = pEditor->FindForm();
	if(!bShow)
	{
		if(pPane->Parent())
		{
			pPane->Parent()->Remove(pPane);
		}
	}
	else if(pForm && !pPane->Parent())
	{
		pForm->Add(pPane);
	}
}

//The children of a form are positioned in its client area. What does not fit at the right moves to the left.
static void PlacePane(Control *pPane, Control *pEditor, const Rect &rArea)
{
	Form *pForm = pEditor->FindForm();
	if(pForm)
	{
		const Rect rClient = pForm->ClientRect();
		int iLeft = rArea.iX - rClient.iX;
		iLeft = (iLeft + rArea.iWidth > rClient.iWidth) ? rClient.iWidth - rArea.iWidth : iLeft;
		pPane->SetBounds((iLeft > 0) ? iLeft : 0, rArea.iY - rClient.iY, rArea.iWidth, rArea.iHeight);
	}
}

void TipPane::SetArea(const Rect &rArea)
{
	PlacePane(this, this->pEditor, rArea);
}

void TipPane::Display(bool bShow)
{
	DisplayPane(this, this->pEditor, bShow);
}

void TipPane::Refresh(const Rect *pArea)
{
	this->Invalidate();
}

ListPane::ListPane(EditorEngine *pEngine)
{
	this->pEngine = pEngine;
	this->SetTabStop(false);
	this->SelectedIndexChanged.Add(this, &ListPane::OnSelected);
	this->ItemActivated.Add(this, &ListPane::OnActivated);
}

void ListPane::SetArea(const Rect &rArea)
{
	PlacePane(this, this->pEditor, rArea);
}

void ListPane::Display(bool bShow)
{
	DisplayPane(this, this->pEditor, bShow);
}

void ListPane::SelectItem(int iIndex)
{
	this->SetSelectedIndex(iIndex);
	this->EnsureVisible(iIndex);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ControlHost::ControlHost(ScintillaEditor *pEditor)
{
	this->pEditor = pEditor;
	this->pTip = NULL;
	this->pList = NULL;
}

ControlHost::~ControlHost(void)
{
	delete this->pTip;
	delete this->pList;
}

Rect ControlHost::Area(void)
{
	return this->pEditor->TextArea().Offset(this->pEditor->FormX(), this->pEditor->FormY());
}

void ControlHost::Refresh(const Rect *pArea)
{
	const Rect rText = this->pEditor->TextArea();
	this->pEditor->Invalidate(pArea ? pArea->Offset(rText.iX, rText.iY) : rText);
}

Rect ControlHost::FormArea(void)
{
	Form *pForm = this->pEditor->FindForm();
	return pForm ? pForm->ClientRect() : Rect();
}

PaneHost *ControlHost::Tip(void)
{
	if(!this->pTip)
	{
		this->pTip = new(std::nothrow) TipPane(this->pEditor->pEngine);
		if(this->pTip)
		{
			this->pTip->pEditor = this->pEditor;
		}
	}
	return this->pTip;
}

ListHost *ControlHost::List(void)
{
	if(!this->pList)
	{
		this->pList = new(std::nothrow) ListPane(this->pEditor->pEngine);
		if(this->pList)
		{
			this->pList->pEditor = this->pEditor;
		}
	}
	return this->pList;
}

//Scintilla lays the text out again when something changed, so only say so when it did.
bool ControlHost::SetBars(int iLines, int iLinePage, int iWidth, int iWidthPage)
{
	ScrollBar *pVertical = &this->pEditor->VBar;
	ScrollBar *pHorizontal = &this->pEditor->HBar;
	const bool bChanged = pVertical->Maximum() != iLines || pVertical->Page() != iLinePage || pHorizontal->Maximum() != iWidth || pHorizontal->Page() != iWidthPage;
	pVertical->SetRange(iLines, iLinePage);
	pHorizontal->SetRange(iWidth, iWidthPage);
	return bChanged;
}

void ControlHost::MoveBars(int iTopLine, int iLeft)
{
	this->pEditor->VBar.SetValue(iTopLine);
	this->pEditor->HBar.SetValue(iLeft);
}

void ControlHost::Notify(const void *pNotification)
{
	const SCNotification *pWhat = (const SCNotification *)pNotification;
	switch(pWhat->nmhdr.code)
	{
		case SCN_MODIFIED:
			if(pWhat->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
			{
				this->pEditor->bTextChanged = true;
			}
			break;
		case SCN_SAVEPOINTREACHED:
		case SCN_SAVEPOINTLEFT:
			this->pEditor->bTextChanged = true;
			break;
		case SCN_MARGINCLICK:
			if(pWhat->margin == MARK_MARGIN)
			{
				this->pEditor->iClickedLine = (int)this->pEditor->Send(SCI_LINEFROMPOSITION, pWhat->position);
				this->pEditor->bMarkClicked = true;
			}
			break;
		case SCN_ZOOM:
			this->pEditor->iNumberDigits = 0; //The numbers have another size.
			break;
	}
	if(!this->pEditor->Notified.IsEmpty())
	{
		const SCNotification *pBefore = this->pEditor->pNotification;
		this->pEditor->pNotification = pWhat;
		this->pEditor->Notified.Raise(this->pEditor);
		this->pEditor->pNotification = pBefore;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ScintillaEditor::ScintillaEditor(void)
	: VBar(true), HBar(false)
{
	this->pEngine = NULL;
	this->pEditMenu = NULL;
	this->pFont = NULL;
	this->pNotification = NULL;
	this->uThemeSum = 0;
	this->bLineNumbers = false;
	this->iNumberDigits = 0;
	this->bCursorLine = true;
	this->bTextChanged = false;
	this->bMarkClicked = false;
	this->iClickedLine = 0;
	this->bAsking = false;
	this->iLastCursor = 0;
	this->iLastAnchor = 0;
	this->bLastOverwrite = false;
	this->iWidth = 200;
	this->iHeight = 100;
	this->SetTabStop(true);
	this->VBar.Scroll.Add(this, &ScintillaEditor::OnVerticalScroll);
	this->HBar.Scroll.Add(this, &ScintillaEditor::OnHorizontalScroll);
	Control::Add(&this->VBar);
	Control::Add(&this->HBar);
	//The C++ library in here throws when it has no memory, unlike the one of TediOS.
	this->pHost = new(std::nothrow) ControlHost(this);
	this->pEngine = this->pHost ? EditorEngine::Create(this->pHost) : NULL;

	this->Send(SCI_SETTABWIDTH, TAB_SIZE);
	this->Send(SCI_SETSCROLLWIDTH, 1);
	this->Send(SCI_SETSCROLLWIDTHTRACKING, true);
	this->Send(SCI_SETCARETWIDTH, CURSOR_WIDTH);
	this->Send(SCI_SETCARETLINEVISIBLEALWAYS, false);
	this->Send(SCI_USEPOPUP, SC_POPUP_NEVER);			//ClickMenu() has it.
	this->Send(SCI_SETMARGINTYPEN, MARK_MARGIN, SC_MARGIN_SYMBOL);
	this->Send(SCI_SETMARGINMASKN, MARK_MARGIN, (1 << LINEMARK_COUNT) - 1);
	this->Send(SCI_SETMARGINSENSITIVEN, MARK_MARGIN, true);
	this->Send(SCI_SETMARGINWIDTHN, MARK_MARGIN, 0);
	this->Send(SCI_SETMARGINTYPEN, NUMBER_MARGIN, SC_MARGIN_NUMBER);
	this->Send(SCI_SETMARGINMASKN, NUMBER_MARGIN, 0);
	this->Send(SCI_SETMARGINWIDTHN, NUMBER_MARGIN, 0);
	for(int iMark = 0; iMark < LINEMARK_COUNT; iMark++)
	{
		this->Send(SCI_MARKERDEFINE, iMark, gMarks[iMark].iSymbol);
	}
	for(int iMark = 0; iMark < LINE_MARKS; iMark++)
	{
		this->Send(SCI_MARKERDEFINE, MARK_LINE + iMark, SC_MARK_BACKGROUND);
	}
	this->Send(SCI_SETMARGINLEFT, 0, TEXT_MARGIN);
	this->SetLanguage(NULL);
	this->Layout();
}

ScintillaEditor::~ScintillaEditor(void)
{
	delete this->pEngine;
	this->pEngine = NULL;
	delete this->pHost;
	delete this->pEditMenu;
}

long ScintillaEditor::Send(uint uMessage, size_t uFirst, long iSecond)
{
	return this->pEngine ? this->pEngine->Send(uMessage, uFirst, iSecond) : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The text:

bool ScintillaEditor::LoadText(const char *pText, long iLength)
{
	const bool bReadOnly = this->ReadOnly();
	long iBreak = 0;
	while(iBreak < iLength && pText[iBreak] != '\n' && pText[iBreak] != '\r')
	{
		iBreak++;
	}
	const bool bCRLF = iBreak + 1 < iLength && pText[iBreak] == '\r' && pText[iBreak + 1] == '\n';

	this->Send(SCI_SETREADONLY, false);
	this->Send(SCI_CANCEL);
	this->Send(SCI_SETUNDOCOLLECTION, false);
	this->Send(SCI_CLEARALL);
	this->Send(SCI_MARKERDELETEALL, (size_t)-1); //Those of all lines are at the first one now.
	this->Send(SCI_SETEOLMODE, bCRLF ? SC_EOL_CRLF : SC_EOL_LF);
	this->Send(SCI_SETSCROLLWIDTH, 1);
	this->Send(SCI_SETSTATUS, SC_STATUS_OK);
	this->Send(SCI_ADDTEXT, iLength, pText);
	const bool bOK = this->pEngine && this->Send(SCI_GETSTATUS) < SC_STATUS_WARN_START && this->Send(SCI_GETSTATUS) == SC_STATUS_OK;
	if(!bOK)
	{
		this->Send(SCI_SETSTATUS, SC_STATUS_OK);
		this->Send(SCI_CLEARALL);
	}
	this->Send(SCI_SETUNDOCOLLECTION, true);
	this->Send(SCI_EMPTYUNDOBUFFER);
	this->Send(SCI_SETSAVEPOINT);
	this->Send(SCI_GOTOPOS, 0);
	this->Send(SCI_SETREADONLY, bReadOnly);
	return bOK;
}

bool ScintillaEditor::LoadFile(const char *sPath, uint uMaxSize, char *sWhy)
{
	uint uLength;
	char *pText = TextFile::Read(sPath, uMaxSize, &uLength, sWhy);
	const bool bOK = pText && this->LoadText(pText, uLength);
	if(pText && !bOK)
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "There is not enough memory for %s.", sPath);
	}
	free(pText);
	return bOK;
}

bool ScintillaEditor::SaveFile(const char *sPath, char *sWhy)
{
	const char *pText = (const char *)this->Send(SCI_GETCHARACTERPOINTER); //Its own text, not a copy.
	if(!pText)
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "There is not enough memory to save.");
		return false;
	}
	if(!TextFile::Write(sPath, pText, (uint)this->Length(), sWhy))
	{
		return false;
	}
	this->SetSaved();
	return true;
}

void ScintillaEditor::InsertText(const char *sText)
{
	if(this->Send(SCI_GETEOLMODE) != SC_EOL_CRLF)
	{
		this->Send(SCI_REPLACESEL, 0, sText);
		return;
	}
	char *pText = (char *)malloc(2 * strlen(sText) + 1);
	int iUsed = 0;
	for(int iPos = 0; pText && sText[iPos]; iPos++)
	{
		if(sText[iPos] == '\n' && (iPos == 0 || sText[iPos - 1] != '\r'))
		{
			pText[iUsed++] = '\r';
		}
		pText[iUsed++] = sText[iPos];
	}
	if(pText)
	{
		pText[iUsed] = '\0';
		this->Send(SCI_REPLACESEL, 0, pText);
	}
	free(pText);
}

char *ScintillaEditor::Text(long *pLength)
{
	const long iLength = this->Length();
	char *pText = (char *)malloc(iLength + 1);
	if(pText)
	{
		pText[0] = '\0';
		this->Send(SCI_GETTEXT, iLength, (long)pText);
	}
	if(pLength)
	{
		*pLength = pText ? iLength : 0;
	}
	return pText;
}

char *ScintillaEditor::SelectedText(long *pLength)
{
	const long iLength = this->Send(SCI_GETSELTEXT); //Without the zero.
	char *pText = (char *)malloc(iLength + 1);
	if(pText)
	{
		pText[0] = '\0';
		this->Send(SCI_GETSELTEXT, 0, (long)pText);
	}
	if(pLength)
	{
		*pLength = pText ? iLength : 0;
	}
	return pText;
}

void ScintillaEditor::Select(long iStart, long iEnd)
{
	this->Send(SCI_ENSUREVISIBLEENFORCEPOLICY, this->Send(SCI_LINEFROMPOSITION, iEnd));
	this->Send(SCI_SETSEL, iStart, iEnd);
}

void ScintillaEditor::GoToLine(int iLine)
{
	this->Send(SCI_ENSUREVISIBLE, iLine);
	this->Send(SCI_GOTOLINE, iLine);
	this->Send(SCI_VERTICALCENTRECARET);
}

bool ScintillaEditor::IsLineVisible(int iLine)
{
	const long iRow = this->Send(SCI_VISIBLEFROMDOCLINE, iLine) - this->Send(SCI_GETFIRSTVISIBLELINE);
	return this->Send(SCI_GETLINEVISIBLE, iLine) && iRow >= 0 && iRow < this->Send(SCI_LINESONSCREEN);
}

//Enter: the new line has the indentation of the one before. False if Scintilla has to do it, like with more than one cursor.
bool ScintillaEditor::NewLine(void)
{
	if(this->ReadOnly() || this->Send(SCI_AUTOCACTIVE) || this->Send(SCI_GETSELECTIONS) > 1)
	{
		return false;
	}
	char sText[1 + MAX_INDENT + 1] = "\n";
	const long iPosition = this->Send(SCI_GETSELECTIONSTART);
	const long iStart = this->Send(SCI_POSITIONFROMLINE, this->Send(SCI_LINEFROMPOSITION, iPosition));
	int iLength = 0;
	while(iStart + iLength < iPosition && iLength < MAX_INDENT)
	{
		const char cChar = (char)this->Send(SCI_GETCHARAT, iStart + iLength);
		if(cChar != ' ' && cChar != '\t')
		{
			break;
		}
		sText[1 + iLength++] = cChar;
	}
	this->IndentLine(iPosition, sText + 1, &iLength, MAX_INDENT);
	sText[1 + iLength] = '\0';
	this->InsertText(sText);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Marks:

void ScintillaEditor::SetMarks(bool bShow)
{
	this->Send(SCI_SETMARGINWIDTHN, MARK_MARGIN, bShow ? MARKS_WIDTH : 0);
}

uint ScintillaEditor::Mark(int iLine)
{
	return (uint)this->Send(SCI_MARKERGET, iLine) & ((1 << LINEMARK_COUNT) - 1);
}

void ScintillaEditor::SetMark(int iLine, uint uMarks)
{
	for(int iMark = 0; iMark < LINE_MARKS; iMark++)
	{
		uMarks |= (uMarks & gLineMarks[iMark].uMark) ? 1 << (MARK_LINE + iMark) : 0;
	}
	for(int iMark = 0; iMark < MARK_LINE + LINE_MARKS; iMark++)
	{
		const uint uBit = 1 << iMark;
		while(!(uMarks & uBit) && (this->Send(SCI_MARKERGET, iLine) & uBit))
		{
			this->Send(SCI_MARKERDELETE, iLine, iMark); //It has two of them after a line with one was joined to another one.
		}
		if((uMarks & uBit) && !(this->Send(SCI_MARKERGET, iLine) & uBit))
		{
			this->Send(SCI_MARKERADD, iLine, iMark);
		}
	}
	this->UpdateCursorLine();
}

void ScintillaEditor::ClearMarks(uint uMarks)
{
	for(int iMark = 0; iMark < LINEMARK_COUNT; iMark++)
	{
		if(uMarks & (1 << iMark))
		{
			this->Send(SCI_MARKERDELETEALL, iMark);
		}
	}
	for(int iMark = 0; iMark < LINE_MARKS; iMark++)
	{
		if(uMarks & gLineMarks[iMark].uMark)
		{
			this->Send(SCI_MARKERDELETEALL, MARK_LINE + iMark);
		}
	}
	this->UpdateCursorLine();
}

int ScintillaEditor::FindMark(int iLine, uint uMarks, bool bForward)
{
	return (int)this->Send(bForward ? SCI_MARKERNEXT : SCI_MARKERPREVIOUS, iLine, (long)uMarks);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int SearchFlags(uint uFlags)
{
	return ((uFlags & FIND_CASE) ? SCFIND_MATCHCASE : 0) | ((uFlags & FIND_WORD) ? SCFIND_WHOLEWORD : 0);
}

bool ScintillaEditor::Find(const char *sText, bool *pWrapped, uint uFlags)
{
	const bool bUp = (uFlags & FIND_UP) != 0;
	const long iEnd = this->Length();
	const long iFrom = this->Send(bUp ? SCI_GETSELECTIONSTART : SCI_GETSELECTIONEND);
	*pWrapped = false;
	if(!*sText)
	{
		return false;
	}
	this->Send(SCI_SETSEARCHFLAGS, SearchFlags(uFlags));
	this->Send(SCI_SETTARGETRANGE, iFrom, bUp ? 0 : iEnd);
	long iFound = this->Send(SCI_SEARCHINTARGET, strlen(sText), sText);
	if(iFound < 0)
	{
		*pWrapped = true;
		this->Send(SCI_SETTARGETRANGE, bUp ? iEnd : 0, bUp ? 0 : iEnd);
		iFound = this->Send(SCI_SEARCHINTARGET, strlen(sText), sText);
	}
	if(iFound < 0)
	{
		return false;
	}
	this->Select(iFound, this->Send(SCI_GETTARGETEND));
	return true;
}

int ScintillaEditor::ReplaceAll(const char *sFind, const char *sReplace, uint uFlags)
{
	int iCount = 0;
	if(!*sFind || this->ReadOnly())
	{
		return 0;
	}
	this->Send(SCI_SETSEARCHFLAGS, SearchFlags(uFlags));
	this->Send(SCI_BEGINUNDOACTION);
	this->Send(SCI_SETTARGETRANGE, 0, this->Length());
	while(this->Send(SCI_SEARCHINTARGET, strlen(sFind), sFind) >= 0)
	{
		this->Send(SCI_REPLACETARGET, strlen(sReplace), sReplace);
		this->Send(SCI_SETTARGETRANGE, this->Send(SCI_GETTARGETEND), this->Length());
		iCount++;
	}
	this->Send(SCI_ENDUNDOACTION);
	return iCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Languages, colors and fonts:

bool ScintillaEditor::SetLanguage(const char *sName)
{
	const LANGUAGE *pLanguage = Languages::Find(sName);
	const bool bFound = this->pEngine && this->pEngine->SetLexer(pLanguage ? pLanguage->sLexer : sName);
	for(int iList = 0; pLanguage && iList < LANGUAGE_WORD_LISTS; iList++)
	{
		if(pLanguage->sWords[iList])
		{
			this->SetKeywords(iList, pLanguage->sWords[iList]);
		}
	}
	//It does not know what the compiler defines, so all parts of an #if have colors.
	this->Send(SCI_SETPROPERTY, (size_t)"lexer.cpp.track.preprocessor", "0");
	this->Send(SCI_SETPROPERTY, (size_t)"lexer.markdown.header.eolfill", "1"); //All of a header, not only the "#".
	this->Send(SCI_SETPROPERTY, (size_t)"lexer.sql.backticks.identifier", "1");
	this->Send(SCI_SETPROPERTY, (size_t)"fold", "1");

	const char *sKinds = bFound ? Languages::Styles((int)this->Send(SCI_GETLEXER)) : NULL;
	for(int iStyle = 0; iStyle < SCINTILLA_STYLES; iStyle++)
	{
		uint uColor = COLOR_TEXT;
		switch((sKinds && *sKinds) ? *sKinds++ : '.')
		{
			case 'c': uColor = COLOR_SYNTAX_COMMENT; break;
			case 's': uColor = COLOR_SYNTAX_STRING; break;
			case 'n': uColor = COLOR_SYNTAX_NUMBER; break;
			case 'k': uColor = COLOR_SYNTAX_KEYWORD; break;
			case 'i': uColor = COLOR_SYNTAX_NAME; break;
			case 'e': uColor = COLOR_ERROR; break;
		}
		this->uStyleFore[iStyle] = uColor;
		this->uStyleBack[iStyle] = COLOR_CONTENT;
		this->bStyleBold[iStyle] = false;
	}
	this->uStyleFore[STYLE_LINENUMBER] = COLOR_GRAY_TEXT;
	this->uStyleBack[STYLE_LINENUMBER] = COLOR_FACE;
	this->uStyleBack[STYLE_BRACELIGHT] = COLOR_SELECT_DIM;
	this->uStyleFore[STYLE_BRACEBAD] = COLOR_ERROR;
	this->uStyleFore[STYLE_INDENTGUIDE] = COLOR_LINE;
	this->uStyleBack[STYLE_CALLTIP] = COLOR_FACE;
	this->ApplyStyles();
	return bFound || !sName;
}

const char *ScintillaEditor::LanguageOfFile(const char *sFileName)
{
	const LANGUAGE *pLanguage = Languages::FindByFile(sFileName);
	return pLanguage ? pLanguage->sName : NULL;
}

void ScintillaEditor::SetKeywords(int iList, const char *sWords)
{
	this->Send(SCI_SETKEYWORDS, iList, sWords);
}

void ScintillaEditor::SetFont(const Font *pFont)
{
	this->pFont = pFont;
	this->ApplyStyles();
}

void ScintillaEditor::SetStyleColors(int iStyle, uint uFore, uint uBack)
{
	if(iStyle >= 0 && iStyle < SCINTILLA_STYLES)
	{
		this->uStyleFore[iStyle] = uFore;
		this->uStyleBack[iStyle] = uBack;
		this->ApplyStyles();
	}
}

void ScintillaEditor::SetStyleBold(int iStyle, bool bBold)
{
	if(iStyle >= 0 && iStyle < SCINTILLA_STYLES)
	{
		this->bStyleBold[iStyle] = bBold;
		this->ApplyStyles();
	}
}

//The colors of Scintilla have red in the lowest byte, and the elements also have how opaque they are in the highest one.
static long ScintillaColor(uint uColor)
{
	uColor = Theme::Color(uColor);
	return ((uColor & 0xFF) << 16) | (uColor & 0xFF00) | ((uColor >> 16) & 0xFF);
}

static long ElementColor(uint uColor)
{
	return 0xFF000000L | ScintillaColor(uColor);
}

//Another number when the user chose another theme.
uint ScintillaEditor::ThemeSum(void)
{
	uint uSum = 1;
	for(uint uColor = 0; uColor < THEME_COLOR_COUNT; uColor++)
	{
		uSum = uSum * 31 + Theme::Value(uColor);
	}
	return uSum;
}

//Scintilla does not know the colors of the theme by name, so it gets all of them again when the theme changes.
void ScintillaEditor::ApplyStyles(void)
{
	const Font *pDrawFont = this->pFont ? this->pFont : Painter::FixedFont();
	this->Send(SCI_STYLESETFONT, STYLE_DEFAULT, pDrawFont ? pDrawFont->Name() : ""); //No name is the font of the BIOS.
	this->Send(SCI_STYLESETSIZE, STYLE_DEFAULT, pDrawFont ? pDrawFont->Size() : FONT_MIN_SIZE);
	this->Send(SCI_STYLESETFORE, STYLE_DEFAULT, ScintillaColor(this->uStyleFore[STYLE_DEFAULT]));
	this->Send(SCI_STYLESETBACK, STYLE_DEFAULT, ScintillaColor(this->uStyleBack[STYLE_DEFAULT]));
	this->Send(SCI_STYLESETBOLD, STYLE_DEFAULT, this->bStyleBold[STYLE_DEFAULT]);
	this->Send(SCI_STYLECLEARALL);
	for(int iStyle = 0; iStyle < SCINTILLA_STYLES; iStyle++)
	{
		if(this->uStyleFore[iStyle] != this->uStyleFore[STYLE_DEFAULT])
		{
			this->Send(SCI_STYLESETFORE, iStyle, ScintillaColor(this->uStyleFore[iStyle]));
		}
		if(this->uStyleBack[iStyle] != this->uStyleBack[STYLE_DEFAULT])
		{
			this->Send(SCI_STYLESETBACK, iStyle, ScintillaColor(this->uStyleBack[iStyle]));
		}
		if(this->bStyleBold[iStyle] != this->bStyleBold[STYLE_DEFAULT])
		{
			this->Send(SCI_STYLESETBOLD, iStyle, this->bStyleBold[iStyle]);
		}
	}
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_TEXT, ElementColor(COLOR_SELECT_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK, ElementColor(COLOR_SELECT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_TEXT, ElementColor(COLOR_SELECT_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_BACK, ElementColor(COLOR_SELECT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_TEXT, ElementColor(COLOR_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK, ElementColor(COLOR_SELECT_DIM));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET, ElementColor(COLOR_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_ADDITIONAL, ElementColor(COLOR_GRAY_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, ElementColor(COLOR_CURRENT_LINE));
	this->bCursorLine = true;
	this->UpdateCursorLine();
	for(int iMark = 0; iMark < LINEMARK_COUNT; iMark++)
	{
		this->Send(SCI_MARKERSETFORE, iMark, ScintillaColor(gMarks[iMark].uColor));
		this->Send(SCI_MARKERSETBACK, iMark, ScintillaColor(gMarks[iMark].uColor));
	}
	for(int iMark = 0; iMark < LINE_MARKS; iMark++)
	{
		this->Send(SCI_MARKERSETBACK, MARK_LINE + iMark, ScintillaColor(gLineMarks[iMark].uColor));
	}
	//SCI_STYLECLEARALL gave the call tip its own colors.
	this->Send(SCI_CALLTIPUSESTYLE, TAB_SIZE);
	this->Send(SCI_CALLTIPSETFORE, ScintillaColor(this->uStyleFore[STYLE_CALLTIP]));
	this->Send(SCI_CALLTIPSETBACK, ScintillaColor(this->uStyleBack[STYLE_CALLTIP]));
	this->Send(SCI_CALLTIPSETFOREHLT, ScintillaColor(COLOR_SYNTAX_KEYWORD));
	this->Send(SCI_SETFOLDMARGINCOLOUR, true, ScintillaColor(COLOR_FACE));
	this->Send(SCI_SETFOLDMARGINHICOLOUR, true, ScintillaColor(COLOR_FACE));
	this->uThemeSum = this->ThemeSum();
	this->iNumberDigits = 0;
	this->UpdateNumberWidth();
}

//For Scintilla the color of the line with the cursor hides the one of a mark, but where a debugger has stopped is more important.
void ScintillaEditor::UpdateCursorLine(void)
{
	const bool bBefore = this->bAsking;
	this->bAsking = true;
	const bool bShow = !(this->Mark(this->CursorLine()) & (LINEMARK_CURRENT | LINEMARK_CALLER));
	if(bShow != this->bCursorLine)
	{
		this->bCursorLine = bShow;
		if(bShow)
		{
			this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, ElementColor(COLOR_CURRENT_LINE));
		}
		else{
			this->Send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK);
		}
	}
	this->bAsking = bBefore;
}

void ScintillaEditor::SetLineNumbers(bool bShow)
{
	this->bLineNumbers = bShow;
	this->iNumberDigits = 0;
	this->Send(SCI_SETMARGINWIDTHN, NUMBER_MARGIN, 0);
	this->UpdateNumberWidth();
}

//When the last line gets another number of digits.
void ScintillaEditor::UpdateNumberWidth(void)
{
	if(!this->bLineNumbers)
	{
		return;
	}
	const bool bBefore = this->bAsking;
	this->bAsking = true;
	int iDigits = 1;
	for(int iLines = this->LineCount(); iLines >= 10; iLines /= 10)
	{
		iDigits++;
	}
	iDigits = (iDigits < MIN_DIGITS) ? MIN_DIGITS : iDigits;
	if(iDigits != this->iNumberDigits)
	{
		this->iNumberDigits = iDigits;
		this->Send(SCI_SETMARGINWIDTHN, NUMBER_MARGIN, iDigits * this->Send(SCI_TEXTWIDTH, STYLE_LINENUMBER, "9") + 2 * TEXT_MARGIN);
	}
	this->bAsking = bBefore;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The control:

Rect ScintillaEditor::TextArea(void)
{
	const int iInsideWidth = this->iWidth - 2 * BORDER - SCROLLBAR_SIZE;
	const int iInsideHeight = this->iHeight - 2 * BORDER - SCROLLBAR_SIZE;
	return Rect(BORDER, BORDER, (iInsideWidth > 0) ? iInsideWidth : 0, (iInsideHeight > 0) ? iInsideHeight : 0);
}

void ScintillaEditor::Layout(void)
{
	const Rect rText = this->TextArea();
	this->VBar.SetBounds(rText.Right(), rText.iY, SCROLLBAR_SIZE, rText.iHeight);
	this->HBar.SetBounds(rText.iX, rText.Bottom(), rText.iWidth, SCROLLBAR_SIZE);
	this->HBar.SetSmallChange(CHAR_WIDTH);
	if(this->pEngine)
	{
		this->pEngine->Resized();
	}
}

void ScintillaEditor::OnResize(void)
{
	this->Layout();
	Control::OnResize();
}

void ScintillaEditor::OnFontChanged(void)
{
	this->ApplyStyles();
	Control::OnFontChanged();
}

void ScintillaEditor::OnVerticalScroll(Component *pSender)
{
	if(this->pEngine)
	{
		this->pEngine->ScrollToLine(this->VBar.Value());
	}
}

void ScintillaEditor::OnHorizontalScroll(Component *pSender)
{
	this->Send(SCI_SETXOFFSET, this->HBar.Value());
}

//Called when Scintilla has done something, also when that was nothing. It can be called again by the handlers.
void ScintillaEditor::Settled(void)
{
	if(!this->pEngine || this->bAsking)
	{
		return; //It is being made or deleted, or it was only asked something.
	}
	this->bAsking = true;
	const long iCursor = this->pEngine->Send(SCI_GETCURRENTPOS, 0, 0);
	const long iAnchor = this->pEngine->Send(SCI_GETANCHOR, 0, 0);
	const bool bOverwrite = this->Overwrite();
	this->bAsking = false;
	const bool bMoved = iCursor != this->iLastCursor || iAnchor != this->iLastAnchor || bOverwrite != this->bLastOverwrite;
	const bool bChanged = this->bTextChanged;
	const bool bClicked = this->bMarkClicked;
	this->iLastCursor = iCursor;
	this->iLastAnchor = iAnchor;
	this->bLastOverwrite = bOverwrite;
	this->bTextChanged = false;
	this->bMarkClicked = false;
	if(bChanged || this->iNumberDigits == 0)
	{
		this->UpdateNumberWidth();
	}
	if(bChanged || bMoved)
	{
		this->UpdateCursorLine();
	}
	if(bChanged)
	{
		this->Changed.Raise(this);
	}
	if(bChanged || bMoved)
	{
		this->CursorMoved.Raise(this);
	}
	if(bClicked)
	{
		this->MarkClicked.Raise(this);
	}
}

void ScintillaEditor::OnPaint(Painter *pPainter)
{
	const Rect rText = this->TextArea();
	const bool bFocused = this->ShowsFocus();
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, bFocused ? COLOR_SELECT : COLOR_BORDER);
	pPainter->FillRect(rText.Right(), rText.Bottom(), SCROLLBAR_SIZE, SCROLLBAR_SIZE, COLOR_FACE); //The corner between the scroll bars.
	if(!this->pEngine)
	{
		pPainter->FillRect(rText, COLOR_CONTENT);
		return;
	}
	this->pEngine->SetFocused(bFocused); //The form can have become inactive, with the focus still here.
	if(this->ThemeSum() != this->uThemeSum)
	{
		this->ApplyStyles();
	}

	const Rect rForm = Rect(this->FormX(), this->FormY(), 0, 0);
	const Rect rBefore = pPainter->Clip();
	const Rect rClip = rBefore.Intersect(rText);
	if(!rClip.IsEmpty())
	{
		pPainter->SetOrigin(rForm.iX + rText.iX, rForm.iY + rText.iY);
		pPainter->SetClip(rClip.Offset(rForm.iX, rForm.iY));
		this->pEngine->Paint(pPainter, rClip.Offset(-rText.iX, -rText.iY));
		pPainter->SetOrigin(rForm.iX, rForm.iY);
		pPainter->SetClip(rBefore.Offset(rForm.iX, rForm.iY));
	}
	if(!this->Enabled())
	{
		pPainter->BlendRect(rText, COLOR_FACE, 128);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ContextMenu *ScintillaEditor::ClickMenu(void)
{
	if(this->GetContextMenu())
	{
		return this->GetContextMenu();
	}
	if(!this->pEditMenu)
	{
		this->pEditMenu = new(std::nothrow) EditMenu(this);
	}
	return this->pEditMenu;
}

void ScintillaEditor::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(this->pEngine && (pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		this->pEngine->Mouse((pMouse->uChanged & MOUSEBUTTON_LEFT) ? MOUSEACTION_DOWN : MOUSEACTION_RIGHT, pMouse->iX - BORDER, pMouse->iY - BORDER, pMouse->uModifiers);
	}
}

void ScintillaEditor::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(this->pEngine)
	{
		this->pEngine->Mouse(MOUSEACTION_MOVE, pMouse->iX - BORDER, pMouse->iY - BORDER, pMouse->uModifiers);
	}
}

void ScintillaEditor::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(this->pEngine && (pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		this->pEngine->Mouse(MOUSEACTION_UP, pMouse->iX - BORDER, pMouse->iY - BORDER, pMouse->uModifiers);
	}
}

void ScintillaEditor::OnMouseLeave(void)
{
	if(this->pEngine)
	{
		this->pEngine->Mouse(MOUSEACTION_LEAVE, 0, 0, 0);
	}
}

bool ScintillaEditor::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(pMouse->uModifiers & KEYMOD_CTRL)
	{
		this->Send((pMouse->iWheel < 0) ? SCI_ZOOMIN : SCI_ZOOMOUT);
	}
	else if(this->pEngine)
	{
		this->pEngine->ScrollToLine(this->VBar.Value() + pMouse->iWheel * Application::Prefs()->WheelLines());
	}
	return true;
}

bool ScintillaEditor::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_RETURN && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)) && this->NewLine())
	{
		return true;
	}
	return this->pEngine && this->pEngine->Key(pKey);
}

void ScintillaEditor::OnGotFocus(void)
{
	this->Invalidate();
	Control::OnGotFocus();
}

void ScintillaEditor::OnLostFocus(void)
{
	if(this->pEngine)
	{
		this->pEngine->SetFocused(false);
	}
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
