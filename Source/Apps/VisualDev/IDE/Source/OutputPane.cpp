////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_OUTPUTPANE_CPP_
#define _VISUALDEV_OUTPUTPANE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    OutputPane, see OutputPane.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/Application/API.h"

#include "OutputPane.h"
#include "CodeEditor.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_LINES		20000	//Of an application that prints without an end: then the first half goes.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The styles of the lines.
enum LINESTYLE {
	LINESTYLE_TEXT = 0,
	LINESTYLE_ERROR,
	LINESTYLE_WARNING,
	LINESTYLE_TITLE
};

static bool Has(const char *sText, const char *sFind)
{
	const uint uFind = strlen(sFind);
	for(; *sText; sText++)
	{
		if(strncmp(sText, sFind, uFind) == 0)
		{
			return true;
		}
	}
	return false;
}

OutputView::OutputView(void)
{
	this->bColors = false;
	this->Send(SCI_SETUNDOCOLLECTION, false);
	this->SetReadOnly(true);
	this->SetStyleColors(LINESTYLE_ERROR, COLOR_ERROR);
	this->SetStyleColors(LINESTYLE_WARNING, COLOR_SYNTAX_NAME);
	this->SetStyleColors(LINESTYLE_TITLE, COLOR_SYNTAX_KEYWORD);
}

void OutputView::ClearText(void)
{
	this->SetReadOnly(false);
	this->Send(SCI_CLEARALL);
	this->Send(SCI_SETSCROLLWIDTH, 1);
	this->SetReadOnly(true);
}

void OutputView::Append(const char *sText)
{
	this->SetReadOnly(false);
	if(this->LineCount() > MAX_LINES)
	{
		this->Send(SCI_DELETERANGE, 0, this->Send(SCI_POSITIONFROMLINE, this->LineCount() / 2));
	}
	const int iFirst = this->LineCount() - 1; //It can go on with a line that has no end yet.
	this->Send(SCI_APPENDTEXT, strlen(sText), sText);
	this->SetReadOnly(true);
	if(this->bColors)
	{
		this->ColorLines(iFirst);
	}
	this->Select(this->Length(), this->Length());
}

void OutputView::ColorLines(int iFirst)
{
	this->Send(SCI_STARTSTYLING, this->Send(SCI_POSITIONFROMLINE, iFirst));
	for(int iLine = iFirst; iLine < this->LineCount(); iLine++)
	{
		const String Line = CodeEditor::LineText(this, iLine);
		const LINESTYLE eStyle = (Has(Line.Text(), "error: ") || Has(Line.Text(), "undefined reference to")) ? LINESTYLE_ERROR
			: Has(Line.Text(), "warning: ") ? LINESTYLE_WARNING : (strncmp(Line.Text(), "----", 4) == 0) ? LINESTYLE_TITLE : LINESTYLE_TEXT;
		this->Send(SCI_SETSTYLING, this->Send(SCI_LINELENGTH, iLine), eStyle);
	}
}

void OutputView::OnDoubleClick(void)
{
	ScintillaEditor::OnDoubleClick();
	this->LineActivated.Raise(this);
}

bool OutputView::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_RETURN)
	{
		this->LineActivated.Raise(this);
		return true;
	}
	return ScintillaEditor::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

OutputPane::OutputPane(void)
{
	static const char * const gNames[OUTPUT_COUNT] = { "Build", "Debug", "Find in Files" };
	this->Tabs.SetTabStop(false);
	this->Add(&this->Tabs);
	for(int iTab = 0; iTab < OUTPUT_COUNT; iTab++)
	{
		(void)this->Tabs.Add(gNames[iTab]);
		this->Views[iTab].SetVisible(iTab == 0);
		this->Views[iTab].LineActivated.Add(this, &OutputPane::OnActivated);
		this->Add(&this->Views[iTab]);
	}
	this->Views[OUTPUT_BUILD].SetColors(true);
	this->Tabs.SelectedIndexChanged.Add(this, &OutputPane::OnTab);
}

void OutputPane::OnResize(void)
{
	Control::OnResize();
	this->Tabs.SetBounds(0, 0, this->Width(), TABSTRIP_HEIGHT);
	for(int iTab = 0; iTab < OUTPUT_COUNT; iTab++)
	{
		this->Views[iTab].SetBounds(0, TABSTRIP_HEIGHT, this->Width(), this->Height() - TABSTRIP_HEIGHT);
	}
}

void OutputPane::OnTab(Component *pSender)
{
	for(int iTab = 0; iTab < OUTPUT_COUNT; iTab++)
	{
		this->Views[iTab].SetVisible(iTab == this->Tabs.SelectedIndex());
	}
}

void OutputPane::Show(OUTPUTTAB eTab)
{
	this->Tabs.SetSelectedIndex(eTab);
}

String OutputPane::Line(OUTPUTTAB eTab, int iLine)
{
	return (iLine >= 0 && iLine < this->LineCount(eTab)) ? CodeEditor::LineText(&this->Views[eTab], iLine) : String();
}

void OutputPane::SelectLine(OUTPUTTAB eTab, int iLine)
{
	OutputView *pView = &this->Views[eTab];
	pView->Select(pView->Send(SCI_GETLINEENDPOSITION, iLine), pView->Send(SCI_POSITIONFROMLINE, iLine)); //The cursor at the start, so that the start can be seen.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ReadNumber(const char **psText, int *pOut)
{
	const char *sText = *psText;
	*pOut = 0;
	while(*sText >= '0' && *sText <= '9' && *pOut < 100000000)
	{
		*pOut = *pOut * 10 + *sText++ - '0';
	}
	const bool bAny = sText != *psText;
	*psText = sText;
	return bAny;
}

//gcc says "In file included from Main.cpp:3," and the linker "C:\Apps\Ld.bxe: Main.cpp:12: undefined ...". So the place can be the first or the
//	second part.
bool OutputPane::FindPlace(const String &Line, OUTPUTPLACE *pOut)
{
	const char *sText = Line.Text();
	while(*sText == ' ')
	{
		sText++;
	}
	static const char * const gBefore[] = { "In file included from ", "from " };
	for(uint uBefore = 0; uBefore < 2; uBefore++)
	{
		sText += (strncmp(sText, gBefore[uBefore], strlen(gBefore[uBefore])) == 0) ? strlen(gBefore[uBefore]) : 0;
	}
	pOut->bWarning = Has(sText, ": warning: ");
	pOut->bError = !pOut->bWarning && (Has(sText, "error: ") || Has(sText, ": undefined reference to ") || Has(sText, ": multiple definition of "));
	for(int iPart = 0; iPart < 2; iPart++)
	{
		const char *sEnd = sText;
		while(*sEnd && !(*sEnd == ':' && sEnd != sText + 1)) //Not the one of a disk.
		{
			sEnd++;
		}
		if(!*sEnd)
		{
			return false;
		}
		const char *sNumber = sEnd + 1;
		if(sEnd != sText && ReadNumber(&sNumber, &pOut->iLine) && pOut->iLine > 0)
		{
			pOut->Path = String(sText, (uint)(sEnd - sText));
			pOut->iColumn = 0;
			if(*sNumber == ':')
			{
				sNumber++;
				(void)ReadNumber(&sNumber, &pOut->iColumn);
			}
			return true;
		}
		sText = sEnd + 1;
		while(*sText == ' ')
		{
			sText++;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
