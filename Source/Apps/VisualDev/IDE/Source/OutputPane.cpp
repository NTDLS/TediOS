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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_LINES		20000	//Of an application that prints without an end: then the first half goes.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void OutputView::OnDoubleClick(void)
{
	SyntaxEditor::OnDoubleClick();
	this->LineActivated.Raise(this);
}

bool OutputView::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_RETURN)
	{
		this->LineActivated.Raise(this);
		return true;
	}
	return SyntaxEditor::OnKeyDown(pKey);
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
		this->Views[iTab].SetReadOnly(true);
		this->Views[iTab].SetVisible(iTab == 0);
		this->Views[iTab].LineActivated.Add(this, &OutputPane::OnActivated);
		this->Add(&this->Views[iTab]);
	}
	this->Views[OUTPUT_BUILD].SetHighlighter(&this->Colors);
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

void OutputPane::ClearText(OUTPUTTAB eTab)
{
	(void)this->Views[eTab].LoadText("", 0);
}

void OutputPane::Append(OUTPUTTAB eTab, const char *sText)
{
	OutputView *pView = &this->Views[eTab];
	TextDocument *pDoc = pView->Document();
	TEXTPOS End;
	End.iLine = pDoc->LineCount() - 1;
	End.iColumn = pDoc->LineLength(End.iLine);
	if(End.iLine > MAX_LINES)
	{
		TEXTPOS Middle;
		Middle.iLine = End.iLine / 2;
		Middle.iColumn = 0;
		int iLength;
		char *sRest = pDoc->GetText(Middle, End, &iLength);
		if(sRest)
		{
			(void)pView->LoadText(sRest, iLength);
			free(sRest);
			End.iLine = pDoc->LineCount() - 1;
		}
	}
	pView->Select(End, End);
	pView->InsertText(sText);
}

String OutputPane::Line(OUTPUTTAB eTab, int iLine)
{
	TextDocument *pDoc = this->Views[eTab].Document();
	return (iLine >= 0 && iLine < pDoc->LineCount()) ? String(pDoc->LineText(iLine), pDoc->LineLength(iLine)) : String();
}

void OutputPane::SelectLine(OUTPUTTAB eTab, int iLine)
{
	OutputView *pView = &this->Views[eTab];
	TEXTPOS Start;
	Start.iLine = iLine;
	Start.iColumn = 0;
	TEXTPOS End = Start;
	End.iColumn = pView->Document()->LineLength(iLine);
	pView->Select(End, Start); //The cursor at the start, so that the start can be seen.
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

//gcc says "In file included from Main.cpp:3," and the linker "C:\Apps\LD.BXE: Main.cpp:12: undefined ...". So the place can be the first or the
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
