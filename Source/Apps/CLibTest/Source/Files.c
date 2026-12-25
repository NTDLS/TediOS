////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Files and directories, with stdio.h and with the functions below it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define _GNU_SOURCE

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <libgen.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#include <sys/stat.h>
#include "Tests.h"

#define DIRECTORY	"/tmp/clibtest"
#define FILE_NAME	DIRECTORY "/file.txt"
#define OTHER_NAME	DIRECTORY "/other.txt"

static void TestStreams(void)
{
	char sText[128];
	FILE *pFile = fopen(FILE_NAME, "w");
	CHECK(pFile != NULL);
	if(!pFile)
	{
		return;
	}
	CHECK(fprintf(pFile, "line %d\n", 1) == 7 && fputs("line 2\n", pFile) >= 0 && putc('x', pFile) == 'x');
	CHECK(ftell(pFile) == 15 && fclose(pFile) == 0);

	pFile = fopen(FILE_NAME, "r+");
	CHECK(pFile && fgets(sText, sizeof(sText), pFile) && strcmp(sText, "line 1\n") == 0);
	CHECK(fseek(pFile, -1, SEEK_END) == 0 && getc(pFile) == 'x' && getc(pFile) == EOF && feof(pFile));
	rewind(pFile);
	CHECK(!feof(pFile) && fwrite("LINE", 1, 4, pFile) == 4 && fflush(pFile) == 0 && fgets(sText, sizeof(sText), pFile));
	CHECK_TEXT(sText, " 1\n");
	CHECK(ungetc('Z', pFile) == 'Z' && getc(pFile) == 'Z');
	fclose(pFile);

	pFile = fopen(FILE_NAME, "a+");
	CHECK(pFile && fputs("end", pFile) >= 0 && ftell(pFile) == 18 && fseek(pFile, 0, SEEK_SET) == 0 && fread(sText, 1, 100, pFile) == 18);
	fclose(pFile);

	errno = 0;
	CHECK(fopen(DIRECTORY "/nothing.txt", "r") == NULL && errno == ENOENT);
	errno = 0;
	CHECK(fopen(FILE_NAME, "wx") == NULL && errno == EEXIST);
	errno = 0;
	CHECK(fopen(DIRECTORY, "w") == NULL && errno == EISDIR);

	//Many small writes, and reading in pieces that do not fit the buffer.
	pFile = fopen(FILE_NAME, "wb");
	for(int iNumber = 0; iNumber < 50000; iNumber++)
	{
		fwrite(&iNumber, sizeof(iNumber), 1, pFile);
	}
	fclose(pFile);
	pFile = fopen(FILE_NAME, "rb");
	int iPart[333];
	int iNext = 0;
	int bGood = 1;
	size_t uRead;
	while((uRead = fread(iPart, sizeof(int), 333, pFile)) > 0)
	{
		for(size_t uIndex = 0; uIndex < uRead; uIndex++)
		{
			bGood &= iPart[uIndex] == iNext++;
		}
	}
	CHECK(bGood && iNext == 50000);
	CHECK(fseek(pFile, 4 * 12345, SEEK_SET) == 0 && fread(iPart, 4, 1, pFile) == 1 && iPart[0] == 12345);
	fclose(pFile);

	char *sLine = NULL;
	size_t uSize = 0;
	pFile = tmpfile();
	CHECK(pFile && fprintf(pFile, "%0500d\nb", 7) == 502);
	rewind(pFile);
	CHECK(getline(&sLine, &uSize, pFile) == 501 && getline(&sLine, &uSize, pFile) == 1 && getline(&sLine, &uSize, pFile) == -1);
	free(sLine);
	fclose(pFile);

	char *sMemory = NULL;
	pFile = open_memstream(&sMemory, &uSize);
	fprintf(pFile, "%s-%d", "memory", 5);
	fclose(pFile);
	CHECK_TEXT(sMemory, "memory-5");
	free(sMemory);
	pFile = fmemopen((void *)"12 34", 5, "r");
	int iA = 0;
	int iB = 0;
	CHECK(pFile && fscanf(pFile, "%d %d", &iA, &iB) == 2 && iA == 12 && iB == 34);
	fclose(pFile);
}

static void TestDescriptors(void)
{
	char sText[64];
	struct stat Info;
	int iFile = open(FILE_NAME, O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(iFile > 2 && write(iFile, "0123456789", 10) == 10);
	CHECK(lseek(iFile, 0, SEEK_CUR) == 10 && lseek(iFile, 5, SEEK_SET) == 5 && read(iFile, sText, 3) == 3 && memcmp(sText, "567", 3) == 0);
	CHECK(pread(iFile, sText, 2, 1) == 2 && sText[0] == '1' && lseek(iFile, 0, SEEK_CUR) == 8);
	CHECK(pwrite(iFile, "AB", 2, 0) == 2 && lseek(iFile, 0, SEEK_CUR) == 8);
	errno = 0;
	CHECK(lseek(iFile, -1, SEEK_SET) == -1 && errno == EINVAL);

	//Past the end: zeros in between.
	CHECK(lseek(iFile, 9000, SEEK_SET) == 9000 && read(iFile, sText, 1) == 0 && fstat(iFile, &Info) == 0 && Info.st_size == 10);
	CHECK(write(iFile, "end", 3) == 3 && fstat(iFile, &Info) == 0 && Info.st_size == 9003);
	CHECK(pread(iFile, sText, 4, 8) == 4 && memcmp(sText, "89\0\0", 4) == 0 && pread(iFile, sText, 5, 8999) == 4 && memcmp(sText, "\0end", 4) == 0);
	CHECK(ftruncate(iFile, 4) == 0 && fstat(iFile, &Info) == 0 && Info.st_size == 4 && pread(iFile, sText, 10, 0) == 4 && memcmp(sText, "AB23", 4) == 0);
	CHECK(ftruncate(iFile, 100) == 0 && fstat(iFile, &Info) == 0 && Info.st_size == 100 && pread(iFile, sText, 1, 99) == 1 && sText[0] == 0);

	//Two numbers for one file share the position. Two times open() does not.
	const int iSecond = dup(iFile);
	CHECK(iSecond >= 0 && lseek(iFile, 1, SEEK_SET) == 1 && read(iSecond, sText, 1) == 1 && sText[0] == 'B' && lseek(iFile, 0, SEEK_CUR) == 2);
	const int iThird = open(FILE_NAME, O_RDONLY);
	CHECK(iThird >= 0 && read(iThird, sText, 1) == 1 && sText[0] == 'A' && lseek(iFile, 0, SEEK_CUR) == 2);
	CHECK(pwrite(iFile, "Z", 1, 0) == 1 && pread(iThird, sText, 1, 0) == 1 && sText[0] == 'Z');
	errno = 0;
	CHECK(write(iThird, "x", 1) == -1 && errno == EBADF);
	CHECK(close(iThird) == 0 && close(iFile) == 0 && write(iSecond, "x", 1) == 1);
	CHECK(dup2(iSecond, 100) == 100 && close(iSecond) == 0 && fsync(100) == 0);
	CHECK((fcntl(100, F_GETFL) & O_ACCMODE) == O_RDWR && fcntl(100, F_SETFL, O_APPEND) == 0 && lseek(100, 0, SEEK_SET) == 0);
	CHECK(write(100, "app", 3) == 3 && fstat(100, &Info) == 0 && Info.st_size == 103);
	const int iFourth = fcntl(100, F_DUPFD, 50);
	CHECK(iFourth == 50 && close(iFourth) == 0 && close(100) == 0);
	errno = 0;
	CHECK(close(100) == -1 && errno == EBADF);

	//Deleted while it is open: it goes when it is closed.
	iFile = open(FILE_NAME, O_RDWR);
	CHECK(iFile >= 0 && unlink(FILE_NAME) == 0 && write(iFile, "still", 5) == 5 && lseek(iFile, 0, SEEK_SET) == 0 && read(iFile, sText, 5) == 5);
	CHECK(close(iFile) == 0 && access(FILE_NAME, F_OK) == -1 && errno == ENOENT);

	iFile = open("/dev/null", O_RDWR);
	CHECK(iFile >= 0 && write(iFile, "x", 1) == 1 && read(iFile, sText, 1) == 0 && close(iFile) == 0);

	int iFiles[OPEN_MAX];
	int iCount = 0;
	while(iCount < OPEN_MAX && (iFiles[iCount] = open("/dev/null", O_RDONLY)) >= 0)
	{
		iCount++;
	}
	CHECK(iCount == OPEN_MAX - 3 && errno == EMFILE);
	while(iCount > 0)
	{
		close(iFiles[--iCount]);
	}
}

static void WriteFile(const char *sPath, const char *sText)
{
	FILE *pFile = fopen(sPath, "w");
	if(pFile)
	{
		fputs(sText, pFile);
		fclose(pFile);
	}
}

void TestFiles(void)
{
	mkdir(DIRECTORY, 0777);
	TestStreams();
	TestDescriptors();
	unlink(FILE_NAME);
	CHECK(rmdir(DIRECTORY) == 0);
}

void TestDirectories(void)
{
	char sText[PATH_MAX];
	char sStart[PATH_MAX];
	struct stat Info;
	struct stat Second;
	CHECK(mkdir(DIRECTORY, 0777) == 0);
	errno = 0;
	CHECK(mkdir(DIRECTORY, 0777) == -1 && errno == EEXIST);
	WriteFile(FILE_NAME, "first");
	WriteFile(OTHER_NAME, "second!");

	CHECK(stat(FILE_NAME, &Info) == 0 && S_ISREG(Info.st_mode) && Info.st_size == 5 && (Info.st_mode & S_IWUSR) && Info.st_nlink == 1);
	CHECK(labs((long)(time(NULL) - Info.st_mtime)) < 5);
	CHECK(stat(DIRECTORY "\\FILE.TXT", &Second) == 0 && Second.st_ino == Info.st_ino);
	CHECK(stat(OTHER_NAME, &Second) == 0 && Second.st_ino != Info.st_ino);
	CHECK(stat(DIRECTORY, &Info) == 0 && S_ISDIR(Info.st_mode) && access(FILE_NAME, R_OK | W_OK) == 0);
	struct utimbuf Times = { 1000000000, 1000000000 };	//9 September 2001, 1:46:40 UTC, in summer.
	CHECK(utime(FILE_NAME, &Times) == 0 && stat(FILE_NAME, &Info) == 0 && Info.st_mtime == 1000000000);
	Times.modtime = 1700000000;							//14 November 2023, in winter.
	CHECK(utime(FILE_NAME, &Times) == 0 && stat(FILE_NAME, &Info) == 0 && Info.st_mtime == 1700000000);

	CHECK(rename(FILE_NAME, OTHER_NAME) == 0 && access(FILE_NAME, F_OK) == -1 && stat(OTHER_NAME, &Info) == 0 && Info.st_size == 5);
	errno = 0;
	CHECK(rename(FILE_NAME, OTHER_NAME) == -1 && errno == ENOENT);
	CHECK(mkdir(DIRECTORY "/sub", 0777) == 0 && rename(OTHER_NAME, DIRECTORY "/sub/moved.txt") == 0);
	errno = 0;
	CHECK(rmdir(DIRECTORY) == -1 && errno == ENOTEMPTY);

	CHECK(getcwd(sStart, sizeof(sStart)) != NULL && chdir(DIRECTORY) == 0 && access("sub/moved.txt", F_OK) == 0);
	CHECK(realpath("sub/../sub/moved.txt", sText) != NULL && strcasecmp(strrchr(sText, '\\'), "\\moved.txt") == 0 && sText[1] == ':');
	for(int iFile = 0; iFile < 80; iFile++)
	{
		snprintf(sText, sizeof(sText), "n%02d.txt", iFile);
		WriteFile(sText, sText);
	}
	DIR *pDirectory = opendir(".");
	int iFiles = 0;
	int iDirectories = 0;
	const struct dirent *pEntry;
	while(pDirectory && (pEntry = readdir(pDirectory)) != NULL)
	{
		iFiles += pEntry->d_type == DT_REG;
		iDirectories += pEntry->d_type == DT_DIR && pEntry->d_name[0] != '.';
	}
	CHECK(iFiles == 80 && iDirectories == 1 && closedir(pDirectory) == 0);
	struct dirent **ppList = NULL;
	const int iCount = scandir(".", &ppList, NULL, alphasort);
	CHECK(iCount >= 81 && strcasecmp(ppList[iCount - 1]->d_name, "sub") == 0);
	for(int iEntry = 0; iEntry < iCount; iEntry++)
	{
		free(ppList[iEntry]);
	}
	free(ppList);
	glob_t Glob;
	CHECK(glob("n1?.txt", 0, NULL, &Glob) == 0 && Glob.gl_pathc == 10 && strcasecmp(Glob.gl_pathv[9], "n19.txt") == 0);
	globfree(&Glob);
	for(int iFile = 0; iFile < 80; iFile++)
	{
		snprintf(sText, sizeof(sText), "n%02d.txt", iFile);
		CHECK(unlink(sText) == 0);
	}
	CHECK(chdir(sStart) == 0 && unlink(DIRECTORY "/sub/moved.txt") == 0 && rmdir(DIRECTORY "/sub") == 0);
	CHECK(remove(DIRECTORY) == 0 && remove(DIRECTORY) == -1 && errno == ENOENT);
	errno = 0;
	CHECK(opendir(DIRECTORY) == NULL && errno == ENOENT);

	char sName[] = "/tmp/abcXXXXXX";
	const int iTemporary = mkstemp(sName);
	CHECK(iTemporary >= 0 && close(iTemporary) == 0 && unlink(sName) == 0);

	strcpy(sText, "C:\\Apps\\Test.txt\\");
	CHECK_TEXT(basename(sText), "Test.txt");
	CHECK_TEXT(dirname(sText), "C:\\Apps");
	CHECK_TEXT(dirname(sText), "C:\\");
	strcpy(sText, "/usr/lib");
	CHECK_TEXT(basename(sText), "lib");
	CHECK_TEXT(dirname(sText), "/usr");
	CHECK_TEXT(dirname(sText), "/");
	strcpy(sText, "name");
	CHECK_TEXT(dirname(sText), ".");
}
