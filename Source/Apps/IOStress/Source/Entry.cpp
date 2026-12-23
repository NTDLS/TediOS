////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IOSTRESS_ENTRY_CPP_
#define _IOSTRESS_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Measures how fast files are written and read, in pieces of several sizes, and checks that what is read is what was written.
        IOStress [directory] [MB]   uses a file of that size, 16 MB if it is not given, in the directory. Without one, in
                                        AppData\IOStress. Each measurement stops after IO_MAX_TIME, and counts what it did until then.
    It measures everything twice: without the write cache of the kernel, and with it. Then it sets the cache back as it was.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IO_DEFAULT_MB		16
#define IO_MAX_TIME			4000		//Milliseconds of one measurement at most.
#define IO_MAX_PIECE		(1024 * 1024)
#define IO_RANDOM_PIECE		4096
#define IO_SMALL_FILES		100
#define IO_SMALL_SIZE		4096
#define IO_SYNC_PIECE		4096
#define IO_MAX_ROWS			32
#define IO_PATH_SIZE		APPLICATION_MAX_PATH

//One line of the table: what was measured, and how fast.
struct IORESULT {
	char sWhat[48];
	uint uKBPerSecond;
	uint uCount;			//Operations, for the ones that count them instead of bytes.
	bool bCount;			//Operations per second instead of KB per second.
};

static int gFailed;
static IORESULT gResults[IO_MAX_ROWS];	//Of the measurement that runs.
static IORESULT gWithout[IO_MAX_ROWS];	//Without the write cache.
static uint gRows;
static byte *gBuffer;		//IO_MAX_PIECE, what is written.
static byte *gRead;			//IO_MAX_PIECE, what is read.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The byte at a position of the test file: the same each time, and different in each piece.
static inline byte PatternAt(ui64 uPosition, uint uRound)
{
	const uint uWord = (uint)(uPosition >> 2) * 2654435761u + uRound * 40503u;
	return (byte)(uWord >> ((uPosition & 3) * 8));
}

static void Fill(byte *pOut, ui64 uPosition, uint uBytes, uint uRound)
{
	for(uint u = 0; u < uBytes; u++)
	{
		pOut[u] = PatternAt(uPosition + u, uRound);
	}
}

//The first position where pIn is not the pattern, or uBytes.
static uint Compare(const byte *pIn, ui64 uPosition, uint uBytes, uint uRound)
{
	for(uint u = 0; u < uBytes; u++)
	{
		if(pIn[u] != PatternAt(uPosition + u, uRound))
		{
			return u;
		}
	}
	return uBytes;
}

static void Fail(const char *sWhat, const char *sDetail)
{
	gFailed++;
	printf("FAIL %s: %s\n", sWhat, sDetail);
}

static IORESULT *AddRow(const char *sWhat)
{
	IORESULT *pRow = &gResults[gRows < IO_MAX_ROWS - 1 ? gRows++ : gRows];
	memset(pRow, 0, sizeof(IORESULT));
	snprintf(pRow->sWhat, sizeof(pRow->sWhat), "%s", sWhat);
	return pRow;
}

static uint PerSecond(ui64 uAmount, uint uTime)
{
	return uTime ? (uint)(uAmount * 1000 / uTime) : (uint)uAmount * 1000;
}

static const char *SizeText(uint uBytes, char *sOut, uint uMaxSize)
{
	if(uBytes >= 1024 * 1024)
	{
		snprintf(sOut, uMaxSize, "%u MB", uBytes >> 20);
	}
	else if(uBytes >= 1024)
	{
		snprintf(sOut, uMaxSize, "%u KB", uBytes >> 10);
	}
	else{
		snprintf(sOut, uMaxSize, "%u B", uBytes);
	}
	return sOut;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes the file from the start in pieces of uPiece, until uSize or the time is over. bNew makes a new file, otherwise it writes over
//	the one that is there. Returns how much was written.
static ui64 WritePass(const char *sPath, uint uPiece, ui64 uSize, bool bNew, uint uRound)
{
	char sSize[16], sWhat[48];
	snprintf(sWhat, sizeof(sWhat), "%s, %s pieces", bNew ? "Write new" : "Write over", SizeText(uPiece, sSize, sizeof(sSize)));
	File Target(sPath, bNew ? (FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) : FILE_WRITE);
	if(!Target.IsOpen())
	{
		Fail(sWhat, FileSystem::LastErrorText());
		return 0;
	}
	ui64 uWritten = 0;
	const uint uStart = GetTickCount();
	while(uWritten < uSize && GetTickCount() - uStart < IO_MAX_TIME)
	{
		Fill(gBuffer, uWritten, uPiece, uRound);
		if(Target.Write(gBuffer, uPiece) != uPiece)
		{
			Fail(sWhat, FileSystem::LastErrorText());
			break;
		}
		uWritten += uPiece;
	}
	Target.Close(); //Part of the time: whatever is still to be done happens here.
	const uint uTime = GetTickCount() - uStart;
	AddRow(sWhat)->uKBPerSecond = PerSecond(uWritten / 1024, uTime);
	return uWritten;
}

//Reads uSize bytes in pieces of uPiece, and checks them.
static void ReadPass(const char *sPath, uint uPiece, ui64 uSize, uint uRound)
{
	char sSize[16], sWhat[48], sDetail[96];
	snprintf(sWhat, sizeof(sWhat), "Read, %s pieces", SizeText(uPiece, sSize, sizeof(sSize)));
	File Source(sPath, FILE_READ);
	if(!Source.IsOpen())
	{
		Fail(sWhat, FileSystem::LastErrorText());
		return;
	}
	ui64 uRead = 0;
	const uint uStart = GetTickCount();
	while(uRead < uSize && GetTickCount() - uStart < IO_MAX_TIME)
	{
		const uint uWant = (uSize - uRead < uPiece) ? (uint)(uSize - uRead) : uPiece;
		const uint uGot = Source.Read(gRead, uWant);
		if(uGot != uWant)
		{
			snprintf(sDetail, sizeof(sDetail), "%u bytes at %llu, not %u", uGot, uRead, uWant);
			Fail(sWhat, sDetail);
			break;
		}
		const uint uSame = Compare(gRead, uRead, uWant, uRound);
		if(uSame != uWant)
		{
			snprintf(sDetail, sizeof(sDetail), "the byte at %llu is not what was written", uRead + uSame);
			Fail(sWhat, sDetail);
			break;
		}
		uRead += uWant;
	}
	const uint uTime = GetTickCount() - uStart;
	AddRow(sWhat)->uKBPerSecond = PerSecond(uRead / 1024, uTime);
}

//Writes IO_RANDOM_PIECE at random places of the file, with the pattern of uRound, until the time is over. Then checks every piece
//	that was written. pWritten has a byte for each piece of the file.
static void RandomPass(const char *sPath, ui64 uSize, uint uRound)
{
	char sDetail[96];
	const uint uPieces = (uint)(uSize / IO_RANDOM_PIECE);
	byte *pWritten = (byte *)calloc(uPieces, 1);
	File Target(sPath, FILE_READ | FILE_WRITE);
	if(!pWritten || !Target.IsOpen() || uPieces == 0)
	{
		Fail("Random writes", "the file can not be opened");
		free(pWritten);
		return;
	}
	uint uRandom = GetTickCount() | 1;
	uint uCount = 0;
	uint uStart = GetTickCount();
	while(GetTickCount() - uStart < IO_MAX_TIME)
	{
		uRandom ^= uRandom << 13;
		uRandom ^= uRandom >> 17;
		uRandom ^= uRandom << 5;
		const uint uPiece = uRandom % uPieces;
		const ui64 uPosition = (ui64)uPiece * IO_RANDOM_PIECE;
		Fill(gBuffer, uPosition, IO_RANDOM_PIECE, uRound);
		if(!Target.Seek(uPosition) || Target.Write(gBuffer, IO_RANDOM_PIECE) != IO_RANDOM_PIECE)
		{
			Fail("Random writes", FileSystem::LastErrorText());
			break;
		}
		pWritten[uPiece] = 1;
		uCount++;
	}
	IORESULT *pRow = AddRow("Random writes, 4 KB");
	pRow->bCount = true;
	pRow->uCount = PerSecond(uCount, GetTickCount() - uStart);

	//Reads at random: the pieces that were written have the new pattern, the others the old one.
	uCount = 0;
	uStart = GetTickCount();
	while(GetTickCount() - uStart < IO_MAX_TIME / 2)
	{
		uRandom ^= uRandom << 13;
		uRandom ^= uRandom >> 17;
		uRandom ^= uRandom << 5;
		const uint uPiece = uRandom % uPieces;
		const ui64 uPosition = (ui64)uPiece * IO_RANDOM_PIECE;
		if(!Target.Seek(uPosition) || Target.Read(gRead, IO_RANDOM_PIECE) != IO_RANDOM_PIECE)
		{
			Fail("Random reads", FileSystem::LastErrorText());
			break;
		}
		if(Compare(gRead, uPosition, IO_RANDOM_PIECE, pWritten[uPiece] ? uRound : uRound - 1) != IO_RANDOM_PIECE)
		{
			snprintf(sDetail, sizeof(sDetail), "the piece at %llu is not what was written", uPosition);
			Fail("Random reads", sDetail);
			break;
		}
		uCount++;
	}
	pRow = AddRow("Random reads, 4 KB");
	pRow->bCount = true;
	pRow->uCount = PerSecond(uCount, GetTickCount() - uStart);
	Target.Close();
	free(pWritten);
}

//Writes IO_SYNC_PIECE after IO_SYNC_PIECE, each followed by a sync, as a database does at the end of each transaction.
static void SyncPass(const char *sPath, uint uRound)
{
	File Target(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	if(!Target.IsOpen())
	{
		Fail("Write 4 KB + sync", FileSystem::LastErrorText());
		return;
	}
	uint uCount = 0;
	const uint uStart = GetTickCount();
	while(GetTickCount() - uStart < IO_MAX_TIME / 2)
	{
		Fill(gBuffer, (ui64)uCount * IO_SYNC_PIECE, IO_SYNC_PIECE, uRound);
		if(Target.Write(gBuffer, IO_SYNC_PIECE) != IO_SYNC_PIECE || !Target.Sync())
		{
			Fail("Write 4 KB + sync", FileSystem::LastErrorText());
			break;
		}
		uCount++;
	}
	IORESULT *pRow = AddRow("Write 4 KB + sync");
	pRow->bCount = true;
	pRow->uCount = PerSecond(uCount, GetTickCount() - uStart);
}

//Makes small files, reads them back, and deletes them.
static void SmallFiles(const char *sDirectory)
{
	char sPath[IO_PATH_SIZE], sDetail[96];
	uint uStart = GetTickCount();
	uint uMade = 0;
	for(uint u = 0; u < IO_SMALL_FILES; u++)
	{
		snprintf(sPath, sizeof(sPath), "%s\\Small%u.bin", sDirectory, u);
		File Target(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
		Fill(gBuffer, 0, IO_SMALL_SIZE, u);
		if(!Target.IsOpen() || Target.Write(gBuffer, IO_SMALL_SIZE) != IO_SMALL_SIZE)
		{
			Fail("Small files", FileSystem::LastErrorText());
			break;
		}
		uMade++;
	}
	IORESULT *pRow = AddRow("Make a 4 KB file");
	pRow->bCount = true;
	pRow->uCount = PerSecond(uMade, GetTickCount() - uStart);

	for(uint u = 0; u < uMade; u++)
	{
		snprintf(sPath, sizeof(sPath), "%s\\Small%u.bin", sDirectory, u);
		File Source(sPath, FILE_READ);
		if(!Source.IsOpen() || Source.Read(gRead, IO_SMALL_SIZE) != IO_SMALL_SIZE || Compare(gRead, 0, IO_SMALL_SIZE, u) != IO_SMALL_SIZE)
		{
			snprintf(sDetail, sizeof(sDetail), "%s is not what was written", sPath);
			Fail("Small files", sDetail);
			break;
		}
	}

	uStart = GetTickCount();
	for(uint u = 0; u < uMade; u++)
	{
		snprintf(sPath, sizeof(sPath), "%s\\Small%u.bin", sDirectory, u);
		if(!FileSystem::DeleteFile(sPath))
		{
			Fail("Deleting small files", FileSystem::LastErrorText());
			break;
		}
	}
	pRow = AddRow("Delete a file");
	pRow->bCount = true;
	pRow->uCount = PerSecond(uMade, GetTickCount() - uStart);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//All measurements, into gResults.
static void RunAll(const char *sDirectory, ui64 uSize)
{
	static const uint Pieces[] = { 512, 4096, 65536, 1024 * 1024 };
	char sPath[IO_PATH_SIZE];
	snprintf(sPath, sizeof(sPath), "%s\\IOStress.bin", sDirectory);
	gRows = 0;
	uint uRound = 1;
	for(uint u = 0; u < sizeof(Pieces) / sizeof(Pieces[0]); u++)
	{
		const ui64 uNew = WritePass(sPath, Pieces[u], uSize, true, uRound);
		ReadPass(sPath, Pieces[u], uNew, uRound);
		uRound++;
		const ui64 uOver = WritePass(sPath, Pieces[u], uNew, false, uRound);
		ReadPass(sPath, Pieces[u], uOver, uRound);
		uRound++;
	}
	//A whole file of the last round, for the random writes.
	const uint uRows = gRows;
	const ui64 uFull = WritePass(sPath, IO_MAX_PIECE, uSize, true, uRound);
	gRows = uRows; //Not a measurement of its own.
	RandomPass(sPath, uFull, uRound + 1);
	SyncPass(sPath, uRound + 2);
	SmallFiles(sDirectory);
	FileSystem::DeleteFile(sPath);
	FileSystem::Sync(sPath); //So that the next measurement does not write what this one left in the cache.
}

//One value of the table, 14 wide.
static void PrintValue(const IORESULT *pRow)
{
	if(pRow->bCount)
	{
		printf(" %10u / s", pRow->uCount);
	}
	else{
		printf(" %9u KB/s", pRow->uKBPerSecond);
	}
}

//gWithout and gResults next to each other, and how many times faster the cache is.
static void PrintTable(void)
{
	printf("%-26s %14s %14s %7s\n", "", "Without cache", "With cache", "Faster");
	for(uint u = 0; u < gRows; u++)
	{
		printf("%-26s", gResults[u].sWhat);
		PrintValue(&gWithout[u]);
		PrintValue(&gResults[u]);
		const uint uBefore = gWithout[u].bCount ? gWithout[u].uCount : gWithout[u].uKBPerSecond;
		const uint uAfter = gResults[u].bCount ? gResults[u].uCount : gResults[u].uKBPerSecond;
		if(uBefore)
		{
			const uint uTenths = (uint)((ui64)uAfter * 10 / uBefore);
			printf(" %5u.%ux\n", uTenths / 10, uTenths % 10);
		}
		else{
			printf("\n");
		}
	}
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sDirectory[IO_PATH_SIZE], sWord[32];
	printf("\n"); //The shell leaves the cursor after the command.
	if(!NextArgument(&sArguments, sDirectory, sizeof(sDirectory)))
	{
		AppSettings::GetPath("IOStress", "", sDirectory);
	}
	uint uLength = strlen(sDirectory);
	if(uLength > 0 && sDirectory[uLength - 1] == '\\')
	{
		sDirectory[--uLength] = '\0';
	}
	FileSystem::CreateDirectory(sDirectory);
	const uint uMegabytes = NextArgument(&sArguments, sWord, sizeof(sWord)) ? (uint)atoi(sWord) : IO_DEFAULT_MB;

	gBuffer = (byte *)malloc(IO_MAX_PIECE);
	gRead = (byte *)malloc(IO_MAX_PIECE);
	if(!gBuffer || !gRead)
	{
		printf("There is not enough memory.\n");
		return 1;
	}
	SYSIOCACHEINFO Cache;
	FileSystem::GetCache(&Cache);
	SYSIOCACHESETTINGS Settings = Cache.Settings;
	printf("A file of %u MB in %s, at most %u s for each, without and with the write cache:\n", uMegabytes, sDirectory,
		IO_MAX_TIME / 1000);
	const uint uStart = GetTickCount();

	Settings.bEnabled = false;
	if(!FileSystem::SetCache(&Settings))
	{
		printf("The write cache could not be turned off: %s.\n", FileSystem::LastErrorText());
		return 1;
	}
	RunAll(sDirectory, (ui64)uMegabytes * 1024 * 1024);
	memcpy(gWithout, gResults, sizeof(gResults));

	Settings.bEnabled = true;
	Settings.sExclude[0] = '\0'; //Also when the disk is excluded.
	const bool bCache = FileSystem::SetCache(&Settings);
	if(!bCache)
	{
		printf("The write cache could not be turned on: %s.\n", FileSystem::LastErrorText());
	}
	else{
		RunAll(sDirectory, (ui64)uMegabytes * 1024 * 1024);
	}
	if(!FileSystem::SetCache(&Cache.Settings))
	{
		printf("The write cache could not be set back: %s.\n", FileSystem::LastErrorText());
	}
	PrintTable();
	printf("%s, in %u s.\n", gFailed ? "Some checks failed" : "Everything read back was right", (GetTickCount() - uStart) / 1000);
	free(gBuffer);
	free(gRead);
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
