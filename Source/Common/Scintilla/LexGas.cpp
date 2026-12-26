////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_LEXGAS_CPP_
#define _SCINTILLA_LEXGAS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A lexer for the assembler of GNU ("as"), as gcc uses it for ".s" and ".S". It finds the parts by where they are: the first name in a statement is the
        instruction, or a label if there is a ":" after it. So it needs no lists. The styles are those of the assembly lexer of Lexilla, SCE_ASM_*.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <cassert>
#include <cstring>
#include <string>
#include <string_view>

#include "ILexer.h"
#include "Scintilla.h"
#include "SciLexer.h"

#include "WordList.h"
#include "LexAccessor.h"
#include "Accessor.h"
#include "StyleContext.h"
#include "LexerModule.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsDigit(int iChar)
{
	return iChar >= '0' && iChar <= '9';
}

static bool IsNameStart(int iChar)
{
	return (iChar >= 'a' && iChar <= 'z') || (iChar >= 'A' && iChar <= 'Z') || iChar == '_' || iChar == '.';
}

static bool IsNameChar(int iChar)
{
	return IsNameStart(iChar) || IsDigit(iChar) || iChar == '$' || iChar == '@';
}

//Like "rep movsb": the instruction comes after it.
static bool IsPrefix(Lexilla::StyleContext &Context)
{
	char sWord[8];
	Context.GetCurrentLowered(sWord, sizeof(sWord));
	return strcmp(sWord, "lock") == 0 || strcmp(sWord, "rep") == 0 || strcmp(sWord, "repe") == 0 || strcmp(sWord, "repz") == 0
		|| strcmp(sWord, "repne") == 0 || strcmp(sWord, "repnz") == 0;
}

static void ColorGas(Sci_PositionU uStart, Sci_Position iLength, int iFirstStyle, Lexilla::WordList *[], Lexilla::Accessor &Styler)
{
	Lexilla::StyleContext Context(uStart, iLength, iFirstStyle, Styler);
	bool bFirst = true;		//There were only labels in this statement.
	for(; Context.More(); Context.Forward())
	{
		if(Context.atLineStart)
		{
			bFirst = true;
			if(Context.state != SCE_ASM_COMMENTBLOCK)
			{
				Context.SetState(SCE_ASM_DEFAULT); //Nothing else goes on in the next line.
			}
		}

		switch(Context.state)
		{
			case SCE_ASM_COMMENTBLOCK:
				if(Context.Match('*', '/'))
				{
					Context.Forward();
					Context.ForwardSetState(SCE_ASM_DEFAULT);
				}
				break;
			case SCE_ASM_STRING:
				if(Context.ch == '\\')
				{
					Context.Forward();
				}
				else if(Context.ch == '"')
				{
					Context.ForwardSetState(SCE_ASM_DEFAULT);
				}
				break;
			case SCE_ASM_CHARACTER: //Its end does not have to be there: 'a is enough.
				if(Context.ch == '\'')
				{
					Context.ForwardSetState(SCE_ASM_DEFAULT);
				}
				else{
					Context.SetState(SCE_ASM_DEFAULT);
				}
				break;
			case SCE_ASM_NUMBER:
			case SCE_ASM_REGISTER:
			case SCE_ASM_IDENTIFIER:
				if(!IsNameChar(Context.ch))
				{
					Context.SetState(SCE_ASM_DEFAULT);
				}
				break;
			case SCE_ASM_CPUINSTRUCTION:
			case SCE_ASM_DIRECTIVE:
				if(!IsNameChar(Context.ch))
				{
					bFirst = Context.ch == ':' || IsPrefix(Context);
					if(Context.ch == ':')
					{
						Context.ChangeState(SCE_ASM_IDENTIFIER); //It was a label.
					}
					Context.SetState(SCE_ASM_DEFAULT);
				}
				break;
		}

		if(Context.state != SCE_ASM_DEFAULT)
		{
			continue;
		}
		if(Context.ch == '#' || Context.Match('/', '/'))
		{
			Context.SetState(SCE_ASM_COMMENT);
		}
		else if(Context.Match('/', '*'))
		{
			Context.SetState(SCE_ASM_COMMENTBLOCK);
			Context.Forward();
		}
		else if(Context.ch == '"')
		{
			Context.SetState(SCE_ASM_STRING);
		}
		else if(Context.ch == '\'')
		{
			Context.SetState(SCE_ASM_CHARACTER);
			Context.Forward();
			if(Context.ch == '\\')
			{
				Context.Forward();
			}
		}
		else if(Context.ch == '%' && IsNameStart(Context.chNext))
		{
			Context.SetState(SCE_ASM_REGISTER);
		}
		else if(IsDigit(Context.ch))
		{
			Context.SetState(SCE_ASM_NUMBER);
		}
		else if(IsNameStart(Context.ch))
		{
			Context.SetState(!bFirst ? SCE_ASM_IDENTIFIER : (Context.ch == '.') ? SCE_ASM_DIRECTIVE : SCE_ASM_CPUINSTRUCTION);
			bFirst = false;
		}
		else if(Context.ch == ';')
		{
			bFirst = true;
		}
	}
	Context.Complete();
}

extern const Lexilla::LexerModule gLexGas;
const Lexilla::LexerModule gLexGas(SCLEX_AS, ColorGas, "gas");

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
