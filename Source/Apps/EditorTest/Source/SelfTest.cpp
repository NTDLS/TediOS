////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EDITORTEST_SELFTEST_CPP_
#define _EDITORTEST_SELFTEST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Text/TextBuffer.h"
#include "../../../Common/Scintilla/Original/lexilla/include/SciLexer.h"

#include "SelfTest.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MANY_LINES	100000

static TextBuffer *pLog;
static int iPassed;
static int iFailed;

#define CHECK(bCondition)	Check((bCondition), #bCondition, __LINE__)

static void Check(bool bOK, const char *sWhat, int iLine)
{
	if(bOK)
	{
		iPassed++;
		return;
	}
	char sText[256];
	iFailed++;
	snprintf(sText, sizeof(sText), "Line %d failed: %s\n", iLine, sWhat);
	pLog->Add(sText);
}

static bool TextIs(ScintillaEditor *pEditor, const char *sText)
{
	char *pText = pEditor->Text();
	const bool bSame = pText && strcmp(pText, sText) == 0;
	free(pText);
	return bSame;
}

static bool Load(ScintillaEditor *pEditor, const char *sText)
{
	return pEditor->LoadText(sText, strlen(sText));
}

static void TestText(ScintillaEditor *pEditor)
{
	bool bWrapped;
	CHECK(Load(pEditor, "one\r\ntwo\r\nthree"));
	CHECK(pEditor->LineCount() == 3 && !pEditor->IsModified() && !pEditor->CanUndo());
	pEditor->Select(3, 3);
	pEditor->Send(SCI_NEWLINE);
	CHECK(TextIs(pEditor, "one\r\n\r\ntwo\r\nthree") && pEditor->IsModified());
	pEditor->Undo();
	CHECK(TextIs(pEditor, "one\r\ntwo\r\nthree") && !pEditor->IsModified() && pEditor->CanRedo());
	CHECK(pEditor->Find("THREE", &bWrapped) && !bWrapped && pEditor->CursorLine() == 2);
	CHECK(pEditor->Find("one", &bWrapped) && bWrapped && pEditor->CursorPosition() == 3);
	CHECK(!pEditor->Find("ONE", &bWrapped, FIND_CASE) && !pEditor->Find("thre", &bWrapped, FIND_WORD));
	CHECK(pEditor->Find("t", &bWrapped, FIND_UP) && bWrapped && pEditor->CursorLine() == 2);
	CHECK(pEditor->ReplaceAll("t", "tt") == 2 && TextIs(pEditor, "one\r\nttwo\r\ntthree"));
	pEditor->Undo();
	CHECK(TextIs(pEditor, "one\r\ntwo\r\nthree"));
	pEditor->SetReadOnly(true);
	pEditor->InsertText("x");
	CHECK(TextIs(pEditor, "one\r\ntwo\r\nthree") && pEditor->ReplaceAll("t", "x") == 0);
	CHECK(Load(pEditor, "a\nb") && pEditor->ReadOnly() && pEditor->Send(SCI_GETEOLMODE) == SC_EOL_LF);
	pEditor->SetReadOnly(false);
}

//Saves and loads, and inserts lines in a text with the other line breaks.
static void TestFiles(ScintillaEditor *pEditor)
{
	const char *sFile = "AppData\\EditorTest\\Test.txt";
	const char *sText = "a\r\nb\nc";
	char sWhy[TEXTFILE_WHY_SIZE] = "";
	FileSystem::CreateDirectory("AppData");
	FileSystem::CreateDirectory("AppData\\EditorTest");
	CHECK(Load(pEditor, sText));
	pEditor->Send(SCI_GOTOPOS, pEditor->Length());
	pEditor->InsertText("d\ne\r\nf");
	CHECK(TextIs(pEditor, "a\r\nb\ncd\r\ne\r\nf") && pEditor->IsModified());
	CHECK(pEditor->SaveFile(sFile, sWhy) && !pEditor->IsModified());
	CHECK(Load(pEditor, "") && pEditor->SaveFile("AppData\\EditorTest\\Empty.txt", sWhy));
	CHECK(pEditor->LoadFile(sFile, 1024, sWhy) && TextIs(pEditor, "a\r\nb\ncd\r\ne\r\nf") && !pEditor->CanUndo());
	CHECK(!pEditor->LoadFile(sFile, 5, sWhy) && sWhy[0] && pEditor->Length() > 0);
	CHECK(!pEditor->LoadFile("AppData\\EditorTest", 1024, sWhy) && !pEditor->LoadFile("AppData\\EditorTest\\No.txt", 1024, sWhy));
	CHECK(!pEditor->SaveFile("AppData\\No\\No.txt", sWhy) && sWhy[0]);
	CHECK(pEditor->LoadFile("AppData\\EditorTest\\Empty.txt", 1024, sWhy) && pEditor->Length() == 0);
	FileSystem::DeleteFile(sFile);
	FileSystem::DeleteFile("AppData\\EditorTest\\Empty.txt");
}

//More than one selection, and one that is a rectangle.
static void TestSelections(ScintillaEditor *pEditor)
{
	CHECK(Load(pEditor, "abc\nabc\nabc"));
	pEditor->Send(SCI_SETMULTIPLESELECTION, true);
	pEditor->Send(SCI_SETADDITIONALSELECTIONTYPING, true);
	pEditor->Send(SCI_SETSELECTION, 1, 1);
	pEditor->Send(SCI_ADDSELECTION, 5, 5);
	pEditor->Send(SCI_ADDSELECTION, 9, 9);
	CHECK(pEditor->Send(SCI_GETSELECTIONS) == 3);
	pEditor->Send(SCI_TAB);
	CHECK(TextIs(pEditor, "a\tbc\na\tbc\na\tbc"));
	pEditor->Undo();
	CHECK(TextIs(pEditor, "abc\nabc\nabc"));
	pEditor->Send(SCI_SETRECTANGULARSELECTIONANCHOR, 1);
	pEditor->Send(SCI_SETRECTANGULARSELECTIONCARET, 10);
	pEditor->Send(SCI_CLEAR);
	CHECK(TextIs(pEditor, "ac\nac\nac"));
	pEditor->Send(SCI_CLEARSELECTIONS);
	pEditor->Send(SCI_SETMULTIPLESELECTION, false);
}

static long StyleOf(ScintillaEditor *pEditor, const char *sWord)
{
	bool bWrapped;
	pEditor->Send(SCI_GOTOPOS, 0);
	pEditor->Send(SCI_COLOURISE, 0, -1);
	return pEditor->Find(sWord, &bWrapped, FIND_CASE) ? pEditor->Send(SCI_GETSTYLEAT, pEditor->Send(SCI_GETSELECTIONSTART)) : -1;
}

static void TestLanguages(ScintillaEditor *pEditor)
{
	static const char *const sLanguages[] = { "cpp", "csharp", "java", "javascript", "json", "sql", "markdown", "yaml", "html", "xml", "css", "python", "lua", "rust",
		"bash", "batch", "asm", "gas", "makefile", "diff", "ini", "perl", "fortran", "haskell" };
	for(uint uLanguage = 0; uLanguage < sizeof(sLanguages) / sizeof(sLanguages[0]); uLanguage++)
	{
		if(!pEditor->SetLanguage(sLanguages[uLanguage]))
		{
			CHECK(!"A language is missing");
			pLog->Add(sLanguages[uLanguage]);
			pLog->Add('\n');
		}
	}
	CHECK(!pEditor->SetLanguage("no such language") && pEditor->SetLanguage(NULL));
	CHECK(strcmp(ScintillaEditor::LanguageOfFile("C:\\a.b\\Main.CPP"), "cpp") == 0 && strcmp(ScintillaEditor::LanguageOfFile("x.h"), "cpp") == 0);
	CHECK(!ScintillaEditor::LanguageOfFile("C:\\a.cpp\\name") && !ScintillaEditor::LanguageOfFile("x.hp"));

	CHECK(pEditor->SetLanguage("cpp") && Load(pEditor, "#include <a.h>\nint iNumber = 1234; //Comment.\nconst char *s = \"text\";\n/*block\nstill*/\n"));
	CHECK(StyleOf(pEditor, "int") == SCE_C_WORD && StyleOf(pEditor, "iNumber") == SCE_C_IDENTIFIER && StyleOf(pEditor, "1234") == SCE_C_NUMBER);
	CHECK(StyleOf(pEditor, "Comment") == SCE_C_COMMENTLINE && StyleOf(pEditor, "text") == SCE_C_STRING && StyleOf(pEditor, "still") == SCE_C_COMMENT);
	CHECK(StyleOf(pEditor, "#include") == SCE_C_PREPROCESSOR);
	CHECK(pEditor->SetLanguage("sql") && Load(pEditor, "SELECT Name FROM Users WHERE Id = 12 -- why\n"));
	CHECK(StyleOf(pEditor, "SELECT") == SCE_SQL_WORD && StyleOf(pEditor, "Users") == SCE_SQL_IDENTIFIER && StyleOf(pEditor, "why") == SCE_SQL_COMMENTLINE);
	CHECK(Load(pEditor, "SELECT `one`, \"two\", 'three' FROM t\n"));
	CHECK(StyleOf(pEditor, "one") == SCE_SQL_QUOTEDIDENTIFIER && StyleOf(pEditor, "two") == SCE_SQL_STRING && StyleOf(pEditor, "three") == SCE_SQL_CHARACTER);
	CHECK(pEditor->SetLanguage("markdown") && Load(pEditor, "# Title\n\nSome **bold** text\n"));
	CHECK(StyleOf(pEditor, "Title") == SCE_MARKDOWN_HEADER1 && StyleOf(pEditor, "bold") == SCE_MARKDOWN_STRONG1);
}

//The assembler of GNU, with our own lexer.
static void TestGas(ScintillaEditor *pEditor)
{
	CHECK(strcmp(ScintillaEditor::LanguageOfFile("memcpy.S"), "gas") == 0 && pEditor->SetLanguage("gas"));
	CHECK(Load(pEditor, "/*Block\nstill*/ .globl\tName\nName: movq $123,%rax\t# Why\n\tjmp Place // Reason\n1:\trep movsb; ret\n\t.string \"text # in\"\n\tcmpb $'#,%bl\n"));
	CHECK(StyleOf(pEditor, "still") == SCE_ASM_COMMENTBLOCK && StyleOf(pEditor, ".globl") == SCE_ASM_DIRECTIVE && StyleOf(pEditor, "Name:") == SCE_ASM_IDENTIFIER);
	CHECK(StyleOf(pEditor, "movq") == SCE_ASM_CPUINSTRUCTION && StyleOf(pEditor, "123") == SCE_ASM_NUMBER && StyleOf(pEditor, "%rax") == SCE_ASM_REGISTER);
	CHECK(StyleOf(pEditor, "Why") == SCE_ASM_COMMENT && StyleOf(pEditor, "Place") == SCE_ASM_IDENTIFIER && StyleOf(pEditor, "Reason") == SCE_ASM_COMMENT);
	CHECK(StyleOf(pEditor, "rep") == SCE_ASM_CPUINSTRUCTION && StyleOf(pEditor, "movsb") == SCE_ASM_CPUINSTRUCTION && StyleOf(pEditor, "ret") == SCE_ASM_CPUINSTRUCTION);
	CHECK(StyleOf(pEditor, "in\"") == SCE_ASM_STRING && StyleOf(pEditor, "cmpb") == SCE_ASM_CPUINSTRUCTION && StyleOf(pEditor, "#,") == SCE_ASM_CHARACTER);
	CHECK(StyleOf(pEditor, "%bl") == SCE_ASM_REGISTER);
}

static void TestMarks(ScintillaEditor *pEditor)
{
	CHECK(pEditor->SetLanguage(NULL) && Load(pEditor, "a\nb\nc\nd\n"));
	pEditor->SetMarks(true);
	pEditor->SetMark(1, LINEMARK_BOOKMARK | LINEMARK_BREAKPOINT);
	pEditor->SetMark(3, LINEMARK_BREAKPOINT | LINEMARK_CURRENT);
	CHECK(pEditor->Mark(0) == 0 && pEditor->Mark(1) == (LINEMARK_BOOKMARK | LINEMARK_BREAKPOINT) && pEditor->Mark(3) == (LINEMARK_BREAKPOINT | LINEMARK_CURRENT));
	CHECK(pEditor->FindMark(0, LINEMARK_BREAKPOINT) == 1 && pEditor->FindMark(2, LINEMARK_BREAKPOINT) == 3 && pEditor->FindMark(4, LINEMARK_BREAKPOINT) == -1);
	CHECK(pEditor->FindMark(2, LINEMARK_BREAKPOINT, false) == 1 && pEditor->FindMark(0, LINEMARK_BREAKPOINT, false) == -1);
	//They move with their lines.
	pEditor->Select(2, 2);
	pEditor->InsertText("new\n");
	CHECK(pEditor->Mark(1) == 0 && pEditor->Mark(2) == (LINEMARK_BOOKMARK | LINEMARK_BREAKPOINT) && pEditor->Mark(4) == (LINEMARK_BREAKPOINT | LINEMARK_CURRENT));
	//Two lines that become one: one call takes both marks away.
	pEditor->SetMark(3, LINEMARK_BREAKPOINT);
	pEditor->Send(SCI_DELETERANGE, pEditor->Send(SCI_GETLINEENDPOSITION, 2), 1);
	CHECK(pEditor->Mark(2) == (LINEMARK_BOOKMARK | LINEMARK_BREAKPOINT));
	pEditor->SetMark(2, LINEMARK_BOOKMARK);
	CHECK(pEditor->Mark(2) == LINEMARK_BOOKMARK);
	pEditor->ClearMarks(LINEMARK_CURRENT | LINEMARK_BOOKMARK);
	CHECK(pEditor->Mark(2) == 0 && pEditor->Mark(3) == LINEMARK_BREAKPOINT);
	CHECK(pEditor->Send(SCI_MARKERGET, 3) == LINEMARK_BREAKPOINT); //Also not the color of the line.
	CHECK(Load(pEditor, "other\ntext\n") && pEditor->FindMark(0, 0xFF) == -1);
	pEditor->SetMarks(false);
}

//The keys that are not those of Scintilla.
class KeyEditor : public ScintillaEditor {
public:
	bool Press(uint uKey, char cCharacter = '\0')
	{
		KEYPRESS Key;
		memset(&Key, 0, sizeof(Key));
		Key.uKey = uKey;
		Key.cCharacter = cCharacter;
		return this->OnKeyDown(&Key);
	}

protected:
	virtual void IndentLine(long iPosition, char *sText, int *pLength, int iSize)
	{
		if(iPosition > 0 && this->Send(SCI_GETCHARAT, iPosition - 1) == '{' && *pLength < iSize)
		{
			sText[(*pLength)++] = '\t';
		}
	}
};

static void TestKeys(void)
{
	KeyEditor *pEditor = new KeyEditor();
	CHECK(Load(pEditor, "\t  one"));
	pEditor->Select(6, 6);
	CHECK(pEditor->Press(KEY_RETURN) && pEditor->Press(KEY_X, 'x') && TextIs(pEditor, "\t  one\n\t  x"));
	pEditor->Undo();
	pEditor->Undo();
	CHECK(TextIs(pEditor, "\t  one"));
	pEditor->Select(1, 1);
	CHECK(pEditor->Press(KEY_RETURN) && TextIs(pEditor, "\t\n\t  one")); //Only what is before the cursor.
	CHECK(Load(pEditor, "\tif {\r\n"));
	pEditor->Select(5, 5);
	CHECK(pEditor->Press(KEY_RETURN) && TextIs(pEditor, "\tif {\r\n\t\t\r\n") && pEditor->CursorPosition() == 9);
	pEditor->Select(1, 5);
	CHECK(pEditor->Press(KEY_RETURN) && TextIs(pEditor, "\t\r\n\t\r\n\t\t\r\n"));
	CHECK(!pEditor->Overwrite() && pEditor->Press(KEY_INSERT) && pEditor->Overwrite());
	pEditor->SetReadOnly(true);
	(void)pEditor->Press(KEY_RETURN);
	CHECK(TextIs(pEditor, "\t\r\n\t\r\n\t\t\r\n"));
	delete pEditor;
}

//Exceptions stay inside of the library.
static void TestExpressions(ScintillaEditor *pEditor)
{
	CHECK(Load(pEditor, "abc 123 def 4567"));
	pEditor->Send(SCI_SETSEARCHFLAGS, SCFIND_REGEXP | SCFIND_CXX11REGEX);
	for(int iTime = 0; iTime < 100; iTime++)
	{
		pEditor->Send(SCI_SETTARGETRANGE, 0, pEditor->Length());
		CHECK(pEditor->Send(SCI_SEARCHINTARGET, 6, "\\d{4}$") == 12);
		pEditor->Send(SCI_SETTARGETRANGE, 0, pEditor->Length());
		CHECK(pEditor->Send(SCI_SEARCHINTARGET, 3, "(((") < 0 && pEditor->Send(SCI_GETSTATUS) == SC_STATUS_WARN_REGEX);
		pEditor->Send(SCI_SETSTATUS, SC_STATUS_OK);
	}
	pEditor->Send(SCI_SETSEARCHFLAGS, 0, 0);
}

static void TestCharacters(ScintillaEditor *pEditor)
{
	const char *sUTF8 = "\xC3\xA9t\xC3\xA9 \xE2\x82\xAC";
	const char *sFont = "\x82t\x82";
	CHECK(Load(pEditor, sFont) && pEditor->Send(SCI_POSITIONAFTER, 0) == 1);
	pEditor->Send(SCI_SETCODEPAGE, SC_CP_UTF8);
	CHECK(Load(pEditor, sUTF8) && pEditor->Send(SCI_POSITIONAFTER, 0) == 2 && pEditor->Send(SCI_COUNTCHARACTERS, 0, pEditor->Length()) == 5);
	const uint uWidth = pEditor->Send(SCI_TEXTWIDTH, STYLE_DEFAULT, "x");
	CHECK(pEditor->Send(SCI_TEXTWIDTH, STYLE_DEFAULT, "\xC3\xA9") == uWidth);
	pEditor->SelectAll();
	pEditor->Send(SCI_UPPERCASE);
	CHECK(TextIs(pEditor, "\xC3\x89T\xC3\x89 \xE2\x82\xAC"));
	pEditor->Send(SCI_SETCODEPAGE, 0);
}

static void TestFolding(ScintillaEditor *pEditor)
{
	CHECK(pEditor->SetLanguage("cpp") && Load(pEditor, "void A(void)\n{\n\tint a;\n\tint b;\n}\nint c;\n"));
	pEditor->Send(SCI_COLOURISE, 0, -1);
	CHECK((pEditor->Send(SCI_GETFOLDLEVEL, 1) & SC_FOLDLEVELHEADERFLAG) != 0 && pEditor->Send(SCI_GETFOLDPARENT, 3) == 1);
	pEditor->Send(SCI_FOLDLINE, 1, SC_FOLDACTION_CONTRACT);
	CHECK(!pEditor->Send(SCI_GETLINEVISIBLE, 3) && pEditor->Send(SCI_GETLINEVISIBLE, 5));
	pEditor->GoToLine(3);
	CHECK(pEditor->Send(SCI_GETLINEVISIBLE, 3) && pEditor->CursorLine() == 3);
}

static void TestPopups(ScintillaEditor *pEditor)
{
	CHECK(Load(pEditor, "pri"));
	pEditor->Send(SCI_GOTOPOS, 3);
	pEditor->Send(SCI_AUTOCSHOW, 3, "print printf private");
	CHECK(pEditor->Send(SCI_AUTOCACTIVE) != 0);
	pEditor->Send(SCI_AUTOCSELECT, 0, "printf");
	pEditor->Send(SCI_AUTOCCOMPLETE);
	CHECK(TextIs(pEditor, "printf") && !pEditor->Send(SCI_AUTOCACTIVE));
	pEditor->Send(SCI_CALLTIPSHOW, 0, "int printf(const char *sFormat, ...)");
	CHECK(pEditor->Send(SCI_CALLTIPACTIVE) != 0);
	pEditor->Send(SCI_CALLTIPCANCEL);
	CHECK(!pEditor->Send(SCI_CALLTIPACTIVE));
}

//A large text, with the time that it takes.
static void TestLarge(ScintillaEditor *pEditor)
{
	TextBuffer Text;
	char sLine[96];
	char sResult[160];
	for(int iLine = 0; iLine < MANY_LINES; iLine++)
	{
		snprintf(sLine, sizeof(sLine), "\tif(iLine == %d) { return \"text\"; } //A comment.\n", iLine);
		Text.Add(sLine);
	}
	CHECK(pEditor->SetLanguage("cpp"));
	uint uStart = GetTickCount();
	CHECK(pEditor->LoadText(Text.Text(), Text.Length()) && pEditor->LineCount() == MANY_LINES + 1);
	const uint uLoad = GetTickCount() - uStart;
	uStart = GetTickCount();
	pEditor->Send(SCI_COLOURISE, 0, -1);
	const uint uColors = GetTickCount() - uStart;
	uStart = GetTickCount();
	CHECK(pEditor->ReplaceAll("text", "other") == MANY_LINES);
	const uint uReplace = GetTickCount() - uStart;
	uStart = GetTickCount();
	pEditor->Undo();
	CHECK(pEditor->Length() == Text.Length());
	snprintf(sResult, sizeof(sResult), "%u KB: loaded in %u ms, colors in %u ms, %d replaced in %u ms, undone in %u ms.\n", Text.Length() / 1024, uLoad, uColors, MANY_LINES,
		uReplace, GetTickCount() - uStart);
	pLog->Add(sResult);
}

//Editors that are made and deleted, on the form and without one.
static void TestMany(Form *pForm)
{
	for(int iEditor = 0; iEditor < 50; iEditor++)
	{
		ScintillaEditor *pEditor = new ScintillaEditor();
		if(iEditor & 1)
		{
			pForm->Add(pEditor);
		}
		pEditor->SetLanguage("python");
		CHECK(Load(pEditor, "def a():\n    return 1\n"));
		pEditor->Send(SCI_AUTOCSHOW, 0, "one two");
		pEditor->Send(SCI_CALLTIPSHOW, 0, "tip");
		delete pEditor;
	}
}

int RunSelfTest(Form *pForm, ScintillaEditor *pEditor)
{
	char sText[96];
	pLog = new TextBuffer();
	iPassed = iFailed = 0;
	TestText(pEditor);
	TestFiles(pEditor);
	TestSelections(pEditor);
	TestLanguages(pEditor);
	TestGas(pEditor);
	TestMarks(pEditor);
	TestKeys();
	TestExpressions(pEditor);
	TestCharacters(pEditor);
	TestFolding(pEditor);
	TestPopups(pEditor);
	TestLarge(pEditor);
	TestMany(pForm);
	snprintf(sText, sizeof(sText), "%d passed, %d failed.\n", iPassed, iFailed);
	pLog->Add(sText);

	File Results;
	FileSystem::CreateDirectory("AppData");
	FileSystem::CreateDirectory("AppData\\EditorTest");
	if(Results.Open(SELFTEST_FILE, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		Results.Write(pLog->Text(), pLog->Length());
	}
	pEditor->LoadText(pLog->Text(), pLog->Length());
	delete pLog;
	return iFailed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
