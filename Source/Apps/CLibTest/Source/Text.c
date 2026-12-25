////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    printf(), scanf(), text, regular expressions and characters of more than one byte.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define _GNU_SOURCE

#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <fnmatch.h>
#include <inttypes.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <regex.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wchar.h>
#include <wctype.h>
#include "Tests.h"

#define PI_LONG			3.14159265358979323846264338327950288L

#define CHECK_PRINT(Expected, ...)	do{ snprintf(sOut, sizeof(sOut), __VA_ARGS__); CHECK_TEXT(sOut, Expected); }while(0)

static void TestPrint(void)
{
	char sOut[512];
	int iCount = 0;
	CHECK_PRINT("42 -42 +42  42", "%d %i %+d % d", 42, -42, 42, 42);
	CHECK_PRINT("[   42][42   ][00042][  042]", "[%5d][%-5d][%05d][%5.3d]", 42, 42, 42, 42);
	CHECK_PRINT("ff FF 0xff 0377 377", "%x %X %#x %#o %o", 255, 255, 255, 255, 255);
	CHECK_PRINT("-128 200 -32768 65535", "%hhd %hhu %hd %hu", (signed char)-128, (unsigned char)200, (short)-32768, (unsigned short)65535);
	CHECK_PRINT("-9223372036854775808 18446744073709551615", "%lld %llu", LLONG_MIN, ULLONG_MAX);
	CHECK_PRINT("9223372036854775807 18446744073709551615 -5", "%ld %zu %td", LONG_MAX, SIZE_MAX, (ptrdiff_t)-5);
	CHECK_PRINT("9223372036854775807 ffffffffffffffff", "%jd %" PRIx64, INTMAX_MAX, UINT64_MAX);
	CHECK_PRINT("abc [  abc][abc  ][ab]", "%s [%5s][%-5s][%.2s]", "abc", "abc", "abc", "abc");
	CHECK_PRINT("[  abc][abc  ][ab]", "[%*s][%*s][%.*s]", 5, "abc", -5, "abc", 2, "abc");
	CHECK_PRINT("x%y 0x1234", "x%%%c %p", 'y', (void *)0x1234);
	CHECK_PRINT("3.141593 3.14 3 3.", "%f %.2f %.0f %#.0f", M_PI, M_PI, M_PI, M_PI);
	CHECK_PRINT("3.141593e+00 1.5E-10 [  2.50][2.50  ][002.50]", "%e %.1E [%6.2f][%-6.2f][%06.2f]", M_PI, 1.5e-10, 2.5, 2.5, 2.5);
	CHECK_PRINT("0.0001 1e-05 100000 1e+06 1.50000", "%g %g %g %g %#g", 1e-4, 1e-5, 1e5, 1e6, 1.5);
	CHECK_PRINT("inf -INF nan 0x1.8p+1", "%f %F %f %a", INFINITY, -INFINITY, NAN, 3.0);
	CHECK_PRINT("0.1000000000000000055511151231257827021181583404541015625", "%.55f", 0.1);
	CHECK_PRINT("1.7976931348623157e+308 4.9406564584124654e-324", "%.17g %.17g", DBL_MAX, 5e-324);
	CHECK_PRINT("3.14159265358979323851 1.18973149535723176502e+4932", "%.20Lf %.20Le", PI_LONG, LDBL_MAX);
	CHECK_PRINT("0.5 2 2 4", "%.1f %.0f %.0f %.0f", 0.45, 1.5, 2.5, 3.5);
	CHECK_PRINT("two one two", "%2$s %1$s %2$s", "one", "two");
	CHECK_PRINT("[  7] 2.50 x", "[%3$*1$d] %2$.2f %4$c", 3, 2.5, 7, 'x');
	CHECK_PRINT("wide \xE2\x82\xAC", "%ls \xE2\x82\xAC", L"wide");
	CHECK(snprintf(sOut, 4, "%s", "abcdef") == 6 && strcmp(sOut, "abc") == 0);
	CHECK(snprintf(NULL, 0, "%d", 12345) == 5);
	snprintf(sOut, sizeof(sOut), "12345%n67", &iCount);
	CHECK(iCount == 5);
	char *sMade = NULL;
	CHECK(asprintf(&sMade, "%0200d", 1) == 200 && sMade && strlen(sMade) == 200);
	free(sMade);
}

static void TestScan(void)
{
	int iA = 0;
	int iB = 0;
	unsigned uC = 0;
	long long iD = 0;
	float fE = 0;
	double fF = 0;
	long double fG = 0;
	char sWord[32] = "";
	char sSet[32] = "";
	int iRead = 0;
	CHECK(sscanf(" 12 -7 ff", "%d%i%x", &iA, &iB, &uC) == 3 && iA == 12 && iB == -7 && uC == 255);
	CHECK(sscanf("0x1F 017", "%i %i", &iA, &iB) == 2 && iA == 31 && iB == 15);
	CHECK(sscanf("-9223372036854775808", "%lld", &iD) == 1 && iD == LLONG_MIN);
	CHECK(sscanf("1.5 -2.5e3 3.25", "%f %lf %Lf", &fE, &fF, &fG) == 3 && fE == 1.5f && fF == -2500 && fG == 3.25L);
	CHECK(sscanf("hello [a-z]=b", "%31s [%31[^]]]%n", sWord, sSet, &iRead) == 2);
	CHECK_TEXT(sWord, "hello");
	CHECK_TEXT(sSet, "a-z");
	CHECK(iRead == 11);
	CHECK(sscanf("12345", "%2d%*1d%d", &iA, &iB) == 2 && iA == 12 && iB == 45);
	CHECK(sscanf("one two", "%2$s %1$s", sWord, sSet) == 2 && strcmp(sWord, "two") == 0 && strcmp(sSet, "one") == 0);
	CHECK(sscanf("x", "%d", &iA) == 0);
	CHECK(sscanf("", "%d", &iA) == EOF);
}

static void TestStrings(void)
{
	char sText[64];
	char *sPlace = NULL;
	strcpy(sText, "a,b;;c");
	CHECK_TEXT(strtok(sText, ",;"), "a");
	CHECK_TEXT(strtok(NULL, ",;"), "b");
	CHECK_TEXT(strtok(NULL, ",;"), "c");
	CHECK(strtok(NULL, ",;") == NULL);
	strcpy(sText, "x::y");
	sPlace = sText;
	CHECK_TEXT(strsep(&sPlace, ":"), "x");
	CHECK_TEXT(strsep(&sPlace, ":"), "");
	CHECK_TEXT(strsep(&sPlace, ":"), "y");
	CHECK(sPlace == NULL);
	CHECK(strcasecmp("HeLLo", "hEllO") == 0 && strncasecmp("ABCx", "abcy", 3) == 0);
	CHECK(strcasestr("The Quick Fox", "qUICK") != NULL && strstr("abcabd", "abd") != NULL);
	CHECK(strspn("112a", "12") == 3 && strcspn("abc1", "123") == 3 && strpbrk("abc", "xc") != NULL);
	CHECK(memmem("abcdef", 6, "cd", 2) != NULL && memrchr("abca", 'a', 4) != NULL);
	CHECK(strlcpy(sText, "abcdef", 4) == 6 && strcmp(sText, "abc") == 0);
	CHECK_TEXT(strerror(ENOENT), "No such file or directory");
	CHECK(strnlen("abcdef", 3) == 3 && *stpcpy(sText, "ab") == '\0' && *strchrnul("abc", 'x') == '\0');
	char *sCopy = strndup("abcdef", 2);
	CHECK_TEXT(sCopy, "ab");
	free(sCopy);
	CHECK(strverscmp("file9", "file10") < 0);
	CHECK(isalpha('a') && !isalpha('1') && isxdigit('F') && toupper('q') == 'Q' && isspace('\t') && ispunct('!'));

	//Lengths around those that memcpy() and strlen() do in one step.
	static char cA[600];
	static char cB[600];
	int bGood = 1;
	for(int iLength = 0; iLength < 520; iLength++)
	{
		for(int iIndex = 0; iIndex < 600; iIndex++)
		{
			cA[iIndex] = (char)(iIndex % 251 + 1);
			cB[iIndex] = 0;
		}
		memcpy(cB + 3, cA + 1, iLength);
		bGood &= memcmp(cB + 3, cA + 1, iLength) == 0 && cB[3 + iLength] == 0 && cB[2] == 0 && (int)strlen(cB + 3) == iLength;
		memmove(cB + 5, cB + 3, iLength);
		bGood &= memcmp(cB + 5, cA + 1, iLength) == 0;
	}
	CHECK(bGood);
}

static void TestRegex(void)
{
	regex_t Regex;
	regmatch_t Match[3];
	char sError[64];
	CHECK(regcomp(&Regex, "([a-z]+)=([0-9]{2,})$", REG_EXTENDED | REG_ICASE) == 0);
	CHECK(regexec(&Regex, "x: Width=1024", 3, Match, 0) == 0);
	CHECK(Match[1].rm_so == 3 && Match[1].rm_eo == 8 && Match[2].rm_so == 9 && Match[2].rm_eo == 13);
	CHECK(regexec(&Regex, "Width=1", 0, NULL, 0) == REG_NOMATCH);
	regfree(&Regex);
	const int iError = regcomp(&Regex, "(a", REG_EXTENDED);
	CHECK(iError != 0 && regerror(iError, &Regex, sError, sizeof(sError)) > 1);
	CHECK(fnmatch("*.[ch]", "main.c", 0) == 0 && fnmatch("*.[ch]", "main.o", 0) == FNM_NOMATCH);
}

static void TestWide(void)
{
	wchar_t sWide[16];
	char sText[32];
	CHECK_TEXT(setlocale(LC_ALL, NULL), "C");
	CHECK(setlocale(LC_CTYPE, "C.UTF-8") != NULL && MB_CUR_MAX > 1);
	CHECK(mbstowcs(sWide, "h\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80", 16) == 4 && sWide[1] == 0xE9 && sWide[2] == 0x20AC && sWide[3] == 0x1F600);
	CHECK(wcstombs(sText, sWide, sizeof(sText)) == 10 && strcmp(sText, "h\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80") == 0);
	CHECK(towupper(0xE9) == 0xC9 && iswalpha(0xE9));
	snprintf(sText, sizeof(sText), "%ls", L"\x20AC");
	CHECK_TEXT(sText, "\xE2\x82\xAC");
	CHECK(swprintf(sWide, 16, L"%d-%ls", 5, L"abc") == 5 && wcscmp(sWide, L"5-abc") == 0);
	CHECK(wcstol(L"123", NULL, 10) == 123);
	CHECK(setlocale(LC_ALL, "C") != NULL && MB_CUR_MAX == 1);
}

void TestText(void)
{
	TestPrint();
	TestScan();
	TestStrings();
	TestRegex();
	TestWide();
}
