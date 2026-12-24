////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CLIBTEST_TESTS_H_
#define _CLIBTEST_TESTS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests of the C library of Common\Newlib. This is C, and compiled like code from others. What fails is displayed with its line.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifdef __cplusplus
extern "C" {
#endif

void Check(int bGood, const char *sWhat, const char *sFile, int iLine);
void CheckText(const char *sGot, const char *sExpected, const char *sFile, int iLine);

#define CHECK(What)				Check((What) ? 1 : 0, #What, __FILE__, __LINE__)
#define CHECK_TEXT(Got, Expected)	CheckText((Got), (Expected), __FILE__, __LINE__)

void TestText(void);		//Text.c
void TestNumbers(void);		//Numbers.c
void TestFiles(void);		//Files.c
void TestDirectories(void);	//Files.c
void TestSystem(void);		//System.c
void TestObjects(void);		//Objects.cpp
void TestThreads(void);		//Objects.cpp

#ifdef __cplusplus
}
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
