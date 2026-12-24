////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DATATEST_ENTRY_CPP_
#define _DATATEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests the JSON, YAML and XML readers in Common/Data, setjmp(), the heap, and copying and deleting directories with FileSystem.
        DataTest                    runs the tests that are built in, and displays the ones that fail.
        DataTest <file> [path]      reads a file and displays the value at the path, or the whole tree without one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/setjmp.h"
#include "../../../Common/Application/API.h"

#include "../../../Common/Text/Text.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct TESTS {
	int iPassed;
	int iFailed;
	const char *sName;		//Of the document being tested.
};

static void Report(TESTS *pTests, bool bPassed, const char *sPath, const char *sGot, const char *sExpected)
{
	if(bPassed)
	{
		pTests->iPassed++;
		return;
	}
	pTests->iFailed++;
	printf("FAIL %s: %s is [%s], not [%s]\n", pTests->sName, sPath, sGot ? sGot : "(none)", sExpected ? sExpected : "(none)");
}

//sExpected NULL: there is no text there.
static void Text(TESTS *pTests, DataDocument *pDocument, const char *sPath, const char *sExpected)
{
	const char *sGot = pDocument->GetText(sPath, NULL);
	const bool bPassed = (!sGot && !sExpected) || (sGot && sExpected && strcmp(sGot, sExpected) == 0);
	Report(pTests, bPassed, sPath, sGot, sExpected);
}

static void Number(TESTS *pTests, DataDocument *pDocument, const char *sPath, int iExpected)
{
	const int iGot = pDocument->GetInt(sPath, -12345);
	char sGot[16], sExpected[16];
	itoa(iGot, sGot);
	itoa(iExpected, sExpected);
	Report(pTests, iGot == iExpected, sPath, sGot, sExpected);
}

static void Count(TESTS *pTests, DataDocument *pDocument, const char *sPath, uint uExpected)
{
	const uint uGot = pDocument->Count(sPath);
	char sGot[16], sExpected[16];
	utoa(uGot, sGot);
	utoa(uExpected, sExpected);
	char sWhat[96];
	snprintf(sWhat, sizeof(sWhat), "Count(%s)", sPath);
	Report(pTests, uGot == uExpected, sWhat, sGot, sExpected);
}

static bool Parse(TESTS *pTests, DataDocument *pDocument, const char *sName, const char *sText, uint uFormat)
{
	pTests->sName = sName;
	if(pDocument->Parse(sText, strlen(sText), uFormat))
	{
		pTests->iPassed++;
		return true;
	}
	pTests->iFailed++;
	printf("FAIL %s: %s, line %d\n", sName, pDocument->ErrorText(), pDocument->ErrorLine());
	return false;
}

//Text that must not be read: the error and its line (0 for any line).
static void Bad(TESTS *pTests, const char *sName, const char *sText, uint uFormat, uint uError, uint uLine)
{
	DataDocument Document;
	const bool bParsed = Document.Parse(sText, strlen(sText), uFormat);
	if(!bParsed && Document.Error() == uError && (!uLine || Document.ErrorLine() == uLine))
	{
		pTests->iPassed++;
		return;
	}
	pTests->iFailed++;
	printf("FAIL %s: %s, line %d, not %s, line %d\n", sName, bParsed ? "it was read" : Document.ErrorText(),
		Document.ErrorLine(), DataDocument::ErrorText(uError), uLine);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestJSON(TESTS *pTests)
{
	DataDocument Document;
	if(Parse(pTests, &Document, "json", 
		"{\n"
		"  \"name\": \"TediOS\",\n"
		"  \"version\": { \"major\": 1, \"minor\": 0 },\n"
		"  \"ports\": [80, 443, -8],\n"
		"  \"debug\": true,\n"
		"  \"nothing\": null,\n"
		"  \"escapes\": \"a\\\"b\\\\c\\n\\u00e9\\ud83d\\ude00/\",\n"
		"  \"users\": [ { \"name\": \"josh\", \"admin\": true }, { \"name\": \"guest\" } ],\n"
		"  \"empty\": {}, \"none\": [],\n"
		"  \"pi\": -3.25e2,\n"
		"  \"a.b\": \"dotted\",\n"
		"  \"matrix\": [[1, 2], [3, 4]]\n"
		"}", DATA_FORMAT_AUTO))
	{
		Text(pTests, &Document, "name", "TediOS");
		Number(pTests, &Document, "version.major", 1);
		Text(pTests, &Document, "version", NULL);
		Number(pTests, &Document, "ports[1]", 443);
		Number(pTests, &Document, "ports[2]", -8);
		Text(pTests, &Document, "ports[3]", NULL);
		Count(pTests, &Document, "ports", 3);
		Text(pTests, &Document, "debug", "true");
		Report(pTests, Document.GetBool("debug") == true, "GetBool(debug)", "", "");
		Text(pTests, &Document, "nothing", NULL);
		Report(pTests, Document.Find("nothing") != NULL, "Find(nothing)", "NULL", "a node");
		Text(pTests, &Document, "escapes", "a\"b\\c\n\xC3\xA9\xF0\x9F\x98\x80/");
		Text(pTests, &Document, "users[0].name", "josh");
		Text(pTests, &Document, "users[1].name", "guest");
		Text(pTests, &Document, "users[1].admin", NULL);
		Count(pTests, &Document, "users", 2);
		Count(pTests, &Document, "users[0]", 2);
		Count(pTests, &Document, "empty", 1);
		Count(pTests, &Document, "none", 0);
		Text(pTests, &Document, "pi", "-3.25e2");
		Text(pTests, &Document, "a\\.b", "dotted");
		Number(pTests, &Document, "matrix[1][0]", 3);
		Number(pTests, &Document, "[1].major", 1);
		Text(pTests, &Document, "missing.deeper", NULL);
		Text(pTests, &Document, "ports[x]", NULL);
		Report(pTests, Document.Format() == DATA_FORMAT_JSON, "Format()", "", "");
	}

	if(Parse(pTests, &Document, "json top array", "[ \"a\", 2, {\"b\": \"c\"} ]", DATA_FORMAT_JSON))
	{
		Text(pTests, &Document, "[0]", "a");
		Text(pTests, &Document, "[2].b", "c");
		Count(pTests, &Document, "", 3);
	}
	if(Parse(pTests, &Document, "json value", " \"alone\" ", DATA_FORMAT_JSON))
	{
		Text(pTests, &Document, "[0]", "alone");
	}

	Bad(pTests, "json comma", "{\"a\": 1,}", DATA_FORMAT_JSON, DATA_ERROR_SYNTAX, 1);
	Bad(pTests, "json open", "{\n\"a\": [1, 2\n", DATA_FORMAT_JSON, DATA_ERROR_SYNTAX, 3);
	Bad(pTests, "json two", "{} {}", DATA_FORMAT_JSON, DATA_ERROR_SYNTAX, 1);
	Bad(pTests, "json number", "[01]", DATA_FORMAT_JSON, DATA_ERROR_SYNTAX, 1);
	Bad(pTests, "json word", "[nope]", DATA_FORMAT_JSON, DATA_ERROR_SYNTAX, 1);
	Bad(pTests, "json empty", "", DATA_FORMAT_JSON, DATA_ERROR_SYNTAX, 0);

	char sDeep[200];
	memset(sDeep, '[', 100);
	memset(sDeep + 100, ']', 99);
	sDeep[199] = '\0';
	Bad(pTests, "json deep", sDeep, DATA_FORMAT_JSON, DATA_ERROR_DEPTH, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestYAML(TESTS *pTests)
{
	DataDocument Document;
	if(Parse(pTests, &Document, "yaml",
		"%YAML 1.2\n"
		"---\n"
		"# Settings\n"
		"name: TediOS   # the name\n"
		"version:\n"
		"  major: 1\n"
		"  minor: 0\n"
		"\n"
		"ports:\n"
		"  - 80\n"
		"  - 443\n"
		"hosts:\n"
		"- alpha\n"
		"- \"beta # not a comment\"\n"
		"users:\n"
		"  - name: josh\n"
		"    admin: yes\n"
		"    groups: [wheel, 'staff', \"it's\"]\n"
		"  - name: guest\n"
		"    shell:\n"
		"  -\n"
		"    name: third\n"
		"matrix:\n"
		"  - - 1\n"
		"    - 2\n"
		"  - - 3\n"
		"empty: ~\n"
		"nulled: null\n"
		"url: http://example.com/a#b\n"
		"time: 12:30\n"
		"quoted: 'it''s \"here\"'\n"
		"escaped: \"tab\\there\\u00e9\"\n"
		"\"key with: colon\": 5\n"
		"inline: {a: 1, b: [x, y], c: }\n"
		"negative:\n"
		"  - -5\n"
		"literal: |\n"
		"  line one\n"
		"    indented\n"
		"\n"
		"  line three\n"
		"folded: >-\n"
		"  one\n"
		"  two\n"
		"\n"
		"  three\n"
		"kept: |+\n"
		"  end\n"
		"\n"
		"after: done\n"
		"...\n"
		"ignored: yes\n", DATA_FORMAT_AUTO))
	{
		Report(pTests, Document.Format() == DATA_FORMAT_YAML, "Format()", "", "");
		Text(pTests, &Document, "name", "TediOS");
		Number(pTests, &Document, "version.minor", 0);
		Number(pTests, &Document, "ports[1]", 443);
		Count(pTests, &Document, "ports", 2);
		Text(pTests, &Document, "hosts[0]", "alpha");
		Text(pTests, &Document, "hosts[1]", "beta # not a comment");
		Count(pTests, &Document, "hosts", 2);
		Text(pTests, &Document, "users[0].name", "josh");
		Report(pTests, Document.GetBool("users[0].admin"), "GetBool(users[0].admin)", "false", "true");
		Text(pTests, &Document, "users[0].groups[1]", "staff");
		Text(pTests, &Document, "users[0].groups[2]", "it's");
		Count(pTests, &Document, "users[0].groups", 3);
		Text(pTests, &Document, "users[1].name", "guest");
		Text(pTests, &Document, "users[1].shell", NULL);
		Report(pTests, Document.Find("users[1].shell") != NULL, "Find(users[1].shell)", "NULL", "a node");
		Text(pTests, &Document, "users[2].name", "third");
		Count(pTests, &Document, "users", 3);
		Number(pTests, &Document, "matrix[0][1]", 2);
		Number(pTests, &Document, "matrix[1][0]", 3);
		Count(pTests, &Document, "matrix[0]", 2);
		Text(pTests, &Document, "empty", NULL);
		Text(pTests, &Document, "nulled", NULL);
		Text(pTests, &Document, "url", "http://example.com/a#b");
		Text(pTests, &Document, "time", "12:30");
		Text(pTests, &Document, "quoted", "it's \"here\"");
		Text(pTests, &Document, "escaped", "tab\there\xC3\xA9");
		Number(pTests, &Document, "key with: colon", 5);
		Number(pTests, &Document, "inline.a", 1);
		Text(pTests, &Document, "inline.b[1]", "y");
		Text(pTests, &Document, "inline.c", NULL);
		Number(pTests, &Document, "negative[0]", -5);
		Text(pTests, &Document, "literal", "line one\n  indented\n\nline three\n");
		Text(pTests, &Document, "folded", "one two\nthree");
		Text(pTests, &Document, "kept", "end\n\n");
		Text(pTests, &Document, "after", "done");
		Text(pTests, &Document, "ignored", NULL);
	}

	if(Parse(pTests, &Document, "yaml top list", "- a\n- b: 1\n  c: 2\n- [x, y]\n", DATA_FORMAT_YAML))
	{
		Text(pTests, &Document, "[0]", "a");
		Number(pTests, &Document, "[1].c", 2);
		Text(pTests, &Document, "[2][1]", "y");
		Count(pTests, &Document, "", 3);
	}
	if(Parse(pTests, &Document, "yaml top flow", "{a: 1, b: two}", DATA_FORMAT_YAML))
	{
		Text(pTests, &Document, "b", "two");
	}
	if(Parse(pTests, &Document, "yaml crlf", "a:\r\n  b: c\r\nd: |\r\n  e\r\n", DATA_FORMAT_YAML))
	{
		Text(pTests, &Document, "a.b", "c");
		Text(pTests, &Document, "d", "e\n");
	}
	if(Parse(pTests, &Document, "yaml empty", "# only a comment\n", DATA_FORMAT_YAML))
	{
		Count(pTests, &Document, "", 0);
	}

	Bad(pTests, "yaml indent", "a:\n  b: 1\n c: 2\n", DATA_FORMAT_YAML, DATA_ERROR_SYNTAX, 3);
	Bad(pTests, "yaml tab", "a:\n\tb: 1\n", DATA_FORMAT_YAML, DATA_ERROR_SYNTAX, 2);
	Bad(pTests, "yaml anchor", "a: &x 1\nb: *x\n", DATA_FORMAT_YAML, DATA_ERROR_UNSUPPORTED, 1);
	Bad(pTests, "yaml tag", "a: !!str 1\n", DATA_FORMAT_YAML, DATA_ERROR_UNSUPPORTED, 1);
	Bad(pTests, "yaml open", "a: [1, 2\n", DATA_FORMAT_YAML, DATA_ERROR_UNSUPPORTED, 1);
	Bad(pTests, "yaml quote", "a: \"x\" y\n", DATA_FORMAT_YAML, DATA_ERROR_SYNTAX, 1);
	Bad(pTests, "yaml mixed", "a: 1\n- b\n", DATA_FORMAT_YAML, DATA_ERROR_SYNTAX, 2);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestXML(TESTS *pTests)
{
	DataDocument Document;
	if(Parse(pTests, &Document, "xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<!-- Settings -->\n"
		"<!DOCTYPE config [ <!ENTITY x \"y\"> ]>\n"
		"<config version=\"2\">\n"
		"  <name>TediOS</name>\n"
		"  <server host='localhost' port=\"8080\">\n"
		"    <path>/files</path>\n"
		"  </server>\n"
		"  <user name=\"josh\" admin=\"true\"/>\n"
		"  <user name=\"guest\"></user>\n"
		"  <!-- a comment -->\n"
		"  <text>  a &lt;b&gt; &amp; &quot;c&quot; &#233;&#x41; &unknown; </text>\n"
		"  <code><![CDATA[if(a < b && c) { }]]></code>\n"
		"  <x:item xmlns:x=\"urn:x\">ns</x:item>\n"
		"  <mixed>one<b>two</b>three</mixed>\n"
		"  <empty/>\n"
		"</config>\n", DATA_FORMAT_AUTO))
	{
		Report(pTests, Document.Format() == DATA_FORMAT_XML, "Format()", "", "");
		Number(pTests, &Document, "config.@version", 2);
		Text(pTests, &Document, "config.name", "TediOS");
		Text(pTests, &Document, "config.server.@host", "localhost");
		Number(pTests, &Document, "config.server.@port", 8080);
		Text(pTests, &Document, "config.server.path", "/files");
		Text(pTests, &Document, "config.server", "");
		Text(pTests, &Document, "config.user.@name", "josh");
		Text(pTests, &Document, "config.user[1].@name", "guest");
		Text(pTests, &Document, "config.user[2].@name", NULL);
		Count(pTests, &Document, "config.user", 2);
		Count(pTests, &Document, "config.server", 1);
		Count(pTests, &Document, "config", 1);
		Text(pTests, &Document, "config.text", "a <b> & \"c\" \xC3\xA9" "A &unknown;");
		Text(pTests, &Document, "config.code", "if(a < b && c) { }");
		Text(pTests, &Document, "config.x:item", "ns");
		Text(pTests, &Document, "config.x:item.@xmlns:x", "urn:x");
		Text(pTests, &Document, "config.mixed", "onethree");
		Text(pTests, &Document, "config.mixed.b", "two");
		Text(pTests, &Document, "config.empty", "");
		Count(pTests, &Document, "config[0]", 10);
	}

	Bad(pTests, "xml end", "<a><b></a></b>", DATA_FORMAT_XML, DATA_ERROR_SYNTAX, 1);
	Bad(pTests, "xml open", "<a>\n<b>\n</b>\n", DATA_FORMAT_XML, DATA_ERROR_SYNTAX, 4);
	Bad(pTests, "xml two roots", "<a/><b/>", DATA_FORMAT_XML, DATA_ERROR_SYNTAX, 1);
	Bad(pTests, "xml attribute", "<a b=c/>", DATA_FORMAT_XML, DATA_ERROR_SYNTAX, 1);
	Bad(pTests, "xml text", "hello", DATA_FORMAT_XML, DATA_ERROR_SYNTAX, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The tree under pNode, a line for each node.
static jmp_buf gPlace;

//Jumps back from a few functions deep.
static void JumpBack(int iDepth, int iValue)
{
	if(iDepth > 0)
	{
		JumpBack(iDepth - 1, iValue);
	}
	longjmp(gPlace, iValue);
}

static void TestJump(TESTS *pTests)
{
	pTests->sName = "setjmp";
	volatile int iRound = 0;
	const int iValue = setjmp(gPlace);
	char sGot[16], sExpected[16];
	itoa(iValue, sGot);
	itoa((iRound == 2) ? 1 : iRound * 7, sExpected); //longjmp() makes 1 of the 0 of the second round.
	Report(pTests, strcmp(sGot, sExpected) == 0, "the value", sGot, sExpected);
	if(iRound < 2)
	{
		iRound = iRound + 1;
		JumpBack(5, (iRound == 2) ? 0 : iRound * 7);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ShowTree(const DataNode *pNode, int iDepth)
{
	for(const DataNode *pChild = pNode->First(); pChild; pChild = pChild->Next())
	{
		for(int i = 0; i < iDepth; i++)
		{
			printf("  ");
		}
		const char *sKind = (pChild->Kind() == DATA_OBJECT) ? " {}" : (pChild->Kind() == DATA_LIST) ? " []" : "";
		printf("%s%s", pChild->Name()[0] ? pChild->Name() : "-", sKind);
		if(pChild->Text() && pChild->Text()[0])
		{
			printf(": %s", pChild->Text());
		}
		printf("\n");
		ShowTree(pChild, iDepth + 1);
	}
}

static int ShowFile(char *sArguments)
{
	printf("\n");
	char *sPath = sArguments;
	while(*sPath == ' ') sPath++;
	char *sDataPath = sPath;
	while(*sDataPath && *sDataPath != ' ') sDataPath++;
	if(*sDataPath)
	{
		*sDataPath++ = '\0';
		while(*sDataPath == ' ') sDataPath++;
	}

	char sFullPath[APPLICATION_MAX_PATH];
	DataDocument Document;
	if(!FullPath(sPath, sFullPath) || !Document.Load(sFullPath))
	{
		printf("%s: %s", sPath, Document.ErrorText());
		if(Document.ErrorLine())
		{
			printf(", line %d", Document.ErrorLine());
		}
		printf(".\n");
		return 1;
	}
	if(!*sDataPath)
	{
		ShowTree(Document.Root(), 0);
		return 0;
	}
	const DataNode *pNode = Document.Find(sDataPath);
	if(!pNode)
	{
		printf("There is nothing at %s.\n", sDataPath);
		return 1;
	}
	if(pNode->Kind() == DATA_VALUE)
	{
		printf("%s\n", pNode->Text() ? pNode->Text() : "(null)");
	}
	else
	{
		ShowTree(pNode, 0);
	}
	return 0;
}

#define TEST_DIRECTORY	"C:\\DataTest.tmp"
#define TEST_FILE_SIZE	100000	//More than one piece of a copy.

static void Check(TESTS *pTests, const char *sWhat, uint uGot, uint uExpected)
{
	char sGot[16], sExpected[16];
	utoa(uGot, sGot);
	utoa(uExpected, sExpected);
	Report(pTests, uGot == uExpected, sWhat, sGot, sExpected);
}

static bool Exists(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info);
}

//Makes a file, or checks that it has what this wrote: each byte is its position.
static bool TestFile(const char *sPath, bool bWrite)
{
	byte *pData = (byte *)malloc(TEST_FILE_SIZE + 1);
	File Test(sPath, bWrite ? (FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) : FILE_READ);
	bool bResult = pData && Test.IsOpen();
	if(bResult && !bWrite)
	{
		bResult = Test.Read(pData, TEST_FILE_SIZE + 1) == TEST_FILE_SIZE;
	}
	for(uint uByte = 0; bResult && uByte < TEST_FILE_SIZE; uByte++)
	{
		const byte uValue = (byte)(uByte * 7 + uByte / 256);
		if(bWrite)
		{
			pData[uByte] = uValue;
		}
		else{
			bResult = pData[uByte] == uValue;
		}
	}
	if(bResult && bWrite)
	{
		bResult = Test.Write(pData, TEST_FILE_SIZE) == TEST_FILE_SIZE;
	}
	free(pData);
	return bResult;
}

//Stops a copy after its first piece.
static bool StopSoon(FILEOPERATION *pOperation)
{
	return pOperation->uDone == 0;
}

//Copying, moving and deleting, in a directory that is deleted at the end.
static void TestFiles(TESTS *pTests)
{
	pTests->sName = "files";
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	if(Exists(TEST_DIRECTORY))
	{
		(void)FileSystem::DeleteTree(TEST_DIRECTORY); //From a test that was stopped.
	}
	Check(pTests, "create", FileSystem::CreateDirectory(TEST_DIRECTORY) && FileSystem::CreateDirectory(TEST_DIRECTORY "\\A")
		&& FileSystem::CreateDirectory(TEST_DIRECTORY "\\A\\Sub") && FileSystem::CreateDirectory(TEST_DIRECTORY "\\A\\Empty")
		&& TestFile(TEST_DIRECTORY "\\A\\One.bin", true) && TestFile(TEST_DIRECTORY "\\A\\Sub\\Two.bin", true), true);

	//More items than the first piece of memory for them.
	bool bMany = true;
	char sPath[64];
	for(uint uFile = 0; uFile < 40; uFile++)
	{
		snprintf(sPath, sizeof(sPath), TEST_DIRECTORY "\\A\\Sub\\Small%u.txt", uFile);
		File Small(sPath, FILE_WRITE | FILE_CREATE);
		bMany = bMany && Small.IsOpen();
	}
	Check(pTests, "many files", bMany, true);

	Check(pTests, "CountTree()", FileSystem::CountTree(TEST_DIRECTORY "\\A", &Operation) ? (uint)Operation.uTotal : 0, 2 * TEST_FILE_SIZE);
	Check(pTests, "CopyTree()", FileSystem::CopyTree(TEST_DIRECTORY "\\A", TEST_DIRECTORY "\\B", &Operation), true);
	Check(pTests, "uDone", (uint)Operation.uDone, 2 * TEST_FILE_SIZE);
	Check(pTests, "the copies", TestFile(TEST_DIRECTORY "\\B\\One.bin", false) && TestFile(TEST_DIRECTORY "\\B\\Sub\\Two.bin", false)
		&& Exists(TEST_DIRECTORY "\\B\\Sub\\Small39.txt") && Exists(TEST_DIRECTORY "\\B\\Empty"), true);
	Check(pTests, "CopyTree() to a directory that exists", FileSystem::CopyTree(TEST_DIRECTORY "\\A", TEST_DIRECTORY "\\B"), true);

	Check(pTests, "CopyTree() into itself", FileSystem::CopyTree(TEST_DIRECTORY "\\A", TEST_DIRECTORY "\\a\\Sub\\C", &Operation), false);
	Check(pTests, "its error", Operation.uError, SFSERROR_INTO_ITSELF);
	Check(pTests, "CopyFile() to itself", FileSystem::CopyFile(TEST_DIRECTORY "\\A\\One.bin", TEST_DIRECTORY "\\A\\One.bin"), false);
	Check(pTests, "the file after that", TestFile(TEST_DIRECTORY "\\A\\One.bin", false), true);
	Check(pTests, "CopyFile() of a directory", FileSystem::CopyFile(TEST_DIRECTORY "\\A", TEST_DIRECTORY "\\C", &Operation), false);
	Check(pTests, "its error", Operation.uError, SFSERROR_IS_DIRECTORY);
	Check(pTests, "CopyTree() of nothing", FileSystem::CopyTree(TEST_DIRECTORY "\\None", TEST_DIRECTORY "\\C", &Operation), false);
	Check(pTests, "its error", Operation.uError, SFSERROR_NOT_FOUND);

	Operation.uDone = 0;
	Operation.OnProgress = StopSoon;
	Check(pTests, "stopping", FileSystem::CopyFile(TEST_DIRECTORY "\\A\\One.bin", TEST_DIRECTORY "\\Half.bin", &Operation), false);
	Check(pTests, "its error", Operation.uError, SFSERROR_CANCELED);
	Check(pTests, "half a file", Exists(TEST_DIRECTORY "\\Half.bin"), false);
	Operation.OnProgress = NULL;

	Check(pTests, "Move() to a directory that exists", FileSystem::Move(TEST_DIRECTORY "\\A", TEST_DIRECTORY "\\B", &Operation), false);
	Check(pTests, "its error", Operation.uError, SFSERROR_EXISTS);
	Check(pTests, "Move()", FileSystem::Move(TEST_DIRECTORY "\\A", TEST_DIRECTORY "\\D", &Operation), true);
	Check(pTests, "the result", !Exists(TEST_DIRECTORY "\\A") && TestFile(TEST_DIRECTORY "\\D\\Sub\\Two.bin", false), true);

	{
		File Open(TEST_DIRECTORY "\\D\\One.bin", FILE_READ);
		Check(pTests, "DeleteTree() of an open file", FileSystem::DeleteTree(TEST_DIRECTORY "\\D", &Operation), false);
		Check(pTests, "its error", Operation.uError, SFSERROR_IN_USE);
	}
	Check(pTests, "DeleteTree()", FileSystem::DeleteTree(TEST_DIRECTORY, &Operation), true);
	Check(pTests, "what is left", Exists(TEST_DIRECTORY), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The heap: a few threads use it at the same time, with blocks of all sizes, and look at every byte.

#define HEAP_THREADS		4
#define HEAP_ROUNDS			40000	//For each thread.
#define HEAP_BLOCKS			1000	//That a thread has at the same time.
#define HEAP_FULL			50000	//Blocks in use, for the time that malloc() takes.

struct HEAPTEST {
	byte *pBlocks[HEAP_BLOCKS];
	uint uSizes[HEAP_BLOCKS];
	uint uSeed;
	uint uWrong;
};

static uint NextRandom(uint *pSeed)
{
	*pSeed = *pSeed * 1103515245 + 12345;
	return *pSeed >> 8;
}

//True if the first uBytes of a block are still what FillBlock() wrote there.
static bool IsFilled(const byte *pBlock, uint uBytes, uint uNumber)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		if(pBlock[uByte] != (byte)(uNumber + uByte))
		{
			return false;
		}
	}
	return true;
}

static void FillBlock(byte *pBlock, uint uBytes, uint uNumber)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		pBlock[uByte] = (byte)(uNumber + uByte);
	}
}

static int HeapThread(void *pArgument)
{
	HEAPTEST *pTest = (HEAPTEST *)pArgument;
	for(uint uRound = 0; uRound < HEAP_ROUNDS; uRound++)
	{
		const uint uBlock = NextRandom(&pTest->uSeed) % HEAP_BLOCKS;
		const uint uKind = NextRandom(&pTest->uSeed) % 16;
		const uint uBytes = 1 + NextRandom(&pTest->uSeed) % (uKind == 0 ? 20000 : uKind < 4 ? 2000 : 200); //Mostly small ones.
		byte *pOld = pTest->pBlocks[uBlock];
		const uint uOld = pTest->uSizes[uBlock];
		byte *pNew;
		pTest->uWrong += IsFilled(pOld, uOld, uBlock) ? 0 : 1;
		if(uKind % 4 == 1)
		{
			pNew = (byte *)realloc(pOld, uBytes);
			pTest->uWrong += (pNew && IsFilled(pNew, (uOld < uBytes) ? uOld : uBytes, uBlock)) ? 0 : 1;
		}
		else{
			free(pOld);
			pNew = (byte *)((uKind % 4 == 2) ? calloc(uBytes, 1) : malloc(uBytes));
			for(uint uByte = 0; pNew && uKind % 4 == 2 && uByte < uBytes; uByte++)
			{
				pTest->uWrong += pNew[uByte] ? 1 : 0;
			}
		}
		pTest->uWrong += (pNew && (uintptr_t)pNew % 16 == 0) ? 0 : 1;
		pTest->pBlocks[uBlock] = pNew;
		pTest->uSizes[uBlock] = pNew ? uBytes : 0;
		FillBlock(pNew, pTest->uSizes[uBlock], uBlock);
	}
	for(uint uBlock = 0; uBlock < HEAP_BLOCKS; uBlock++)
	{
		pTest->uWrong += IsFilled(pTest->pBlocks[uBlock], pTest->uSizes[uBlock], uBlock) ? 0 : 1;
		free(pTest->pBlocks[uBlock]);
	}
	return 0;
}

//How many milliseconds it takes to get and free a block, many times.
static uint HeapTime(void)
{
	const uint uStart = GetTickCount();
	for(uint uTime = 0; uTime < 20000; uTime++)
	{
		free(malloc(200));
	}
	return GetTickCount() - uStart;
}

static void TestHeap(TESTS *pTests)
{
	pTests->sName = "heap";
	const uint uEmptyTime = HeapTime();

	HEAPTEST *pThreads = (HEAPTEST *)calloc(HEAP_THREADS, sizeof(HEAPTEST));
	uint uIds[HEAP_THREADS];
	uint uStarted = 0;
	for(uint uThread = 0; pThreads && uThread < HEAP_THREADS; uThread++)
	{
		pThreads[uThread].uSeed = uThread + 1;
		uStarted += CreateThread(HeapThread, &pThreads[uThread], &uIds[uStarted]) ? 1 : 0;
	}
	Check(pTests, "threads", uStarted, HEAP_THREADS);
	uint uWrong = 0;
	for(uint uThread = 0; uThread < uStarted; uThread++)
	{
		int iCode;
		WaitThread(uIds[uThread], WAIT_FOREVER, &iCode);
	}
	for(uint uThread = 0; uThread < uStarted; uThread++)
	{
		uWrong += pThreads[uThread].uWrong;
	}
	Check(pTests, "wrong blocks", uWrong, 0);
	free(pThreads);

	//With many blocks in use it must not be much slower. It was once: malloc() looked at all of them.
	void **pFull = (void **)calloc(HEAP_FULL, sizeof(void *));
	for(uint uBlock = 0; pFull && uBlock < HEAP_FULL; uBlock++)
	{
		pFull[uBlock] = malloc(48);
	}
	const uint uFullTime = HeapTime();
	Check(pTests, "fast when it is full", uFullTime <= uEmptyTime * 10 + 100, true);
	for(uint uBlock = 0; pFull && uBlock < HEAP_FULL; uBlock++)
	{
		free(pFull[uBlock]);
	}
	free(pFull);
	Check(pTests, "malloc(0)", malloc(0) == NULL, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	char sArguments[APPLICATION_MAX_ARGUMENTS];
	strncpy(sArguments, GetArguments(), sizeof(sArguments) - 1);
	sArguments[sizeof(sArguments) - 1] = '\0';
	if(sArguments[0])
	{
		return ShowFile(sArguments);
	}

	TESTS Tests;
	Tests.iPassed = 0;
	Tests.iFailed = 0;
	TestJSON(&Tests);
	TestYAML(&Tests);
	TestXML(&Tests);
	TestJump(&Tests);
	TestHeap(&Tests);
	TestFiles(&Tests);
	printf("\n%d passed, %d failed.\n", Tests.iPassed, Tests.iFailed);
	return Tests.iFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
