////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NETSTRESS_ENTRY_CPP_
#define _NETSTRESS_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TCP under load, and how fast it is. No files are used, so only the network counts.
        NetStress [seconds] [connections]   talks to itself, over the loopback: some connections send, some receive, and some are made and
                                                closed again and again. Everything that arrives is checked.
        NetStress /server                   waits for another system on NET_PORT, which can measure the network card that way. CTRL+C stops it.

    The first byte of a connection says what the other side wants:
        S   Send me data until I close the connection.
        R   Receive data until I am done, and then send how much was right: 8 bytes, the lowest first.
        E   Send the next byte back.
    The data is always the same: the bytes of PatternAt(), which start again after PATTERN_BYTES.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NET_PORT			5201
#define NET_PIECE			32768
#define NET_TIMEOUT_MS		20000
#define PATTERN_BYTES		65521	//A prime, so no part of a packet or buffer is at the same place in it again.
#define DEFAULT_SECONDS		20
#define DEFAULT_CONNECTIONS	12
#define MAX_CONNECTIONS		64
#define MAX_SERVED			128

//What one thread of the test did.
struct WORKER {
	uint uThread;
	char cKind;				//'S', 'R' or 'E', see above.
	ui64 uBytes;
	uint uConnections;
	const char *sStep;		//What the connection is doing, for the message if it fails.
	uint uStart;
};

//A connection of the server.
struct SERVED {
	TcpConnection Connection;
	uint uThread;
	volatile bool bEnded;
};

static byte *gPattern;		//PATTERN_BYTES + NET_PIECE, so that a piece can start anywhere in it.
static volatile bool gStop;			//The time is up: no new connections.
static volatile bool gStopServer;	//After that, when the last connection was served.
static volatile uint gFailed;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static byte PatternAt(uint uPosition)
{
	return (byte)(((uPosition % PATTERN_BYTES) * 2654435761u) >> 24);
}

static void Fail(const char *sWhat)
{
	(void)AtomicAdd(&gFailed, 1);
	printf("FAIL %s\n", sWhat);
}

//Sends the pattern until the time is up or the other side closes. Returns how much.
static ui64 SendPattern(TcpConnection *pConnection, bool bUntilStop)
{
	ui64 uSent = 0;
	while(!(bUntilStop && gStop) && pConnection->Send(gPattern + uSent % PATTERN_BYTES, NET_PIECE) == NET_PIECE)
	{
		uSent += NET_PIECE;
	}
	return uSent;
}

//Receives the pattern until uMaxBytes, the end or gStop. Returns how much was right before the first wrong byte. *pbWrong: there was one.
static ui64 ReceivePattern(TcpConnection *pConnection, ui64 uMaxBytes, bool bUntilStop, bool *pbWrong)
{
	byte *pBuffer = (byte *)malloc(NET_PIECE);
	ui64 uReceived = 0;
	*pbWrong = (pBuffer == NULL);
	while(!*pbWrong && uReceived < uMaxBytes && !(bUntilStop && gStop))
	{
		const uint uGot = pConnection->Receive(pBuffer, NET_PIECE, NET_TIMEOUT_MS);
		if(uGot == 0 || uGot > NET_PIECE) //The end, or an error.
		{
			break;
		}
		*pbWrong = memcmp(pBuffer, gPattern + uReceived % PATTERN_BYTES, uGot) != 0;
		uReceived += *pbWrong ? 0 : uGot;
	}
	free(pBuffer);
	return uReceived;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The server.

static int ServeThread(void *pArgument)
{
	SERVED *pServed = (SERVED *)pArgument;
	TcpConnection *pConnection = &pServed->Connection;
	char cKind = 0;
	bool bWrong = false;
	if(pConnection->ReceiveExact(&cKind, 1, NET_TIMEOUT_MS))
	{
		if(cKind == 'S')
		{
			(void)SendPattern(pConnection, false);
		}
		else if(cKind == 'R')
		{
			ui64 uWanted = 0;
			if(pConnection->ReceiveExact(&uWanted, sizeof(uWanted), NET_TIMEOUT_MS))
			{
				const ui64 uRight = ReceivePattern(pConnection, uWanted, false, &bWrong);
				(void)pConnection->Send(&uRight, sizeof(uRight));
			}
		}
		else if(cKind == 'E' && pConnection->ReceiveExact(&cKind, 1, NET_TIMEOUT_MS))
		{
			(void)pConnection->Send(&cKind, 1);
		}
	}
	if(bWrong)
	{
		Fail("The server received wrong data.");
	}
	pConnection->Close();
	pServed->bEnded = true;
	return 0;
}

//Frees the connections whose threads have ended, or with bAll waits for all of them.
static void FreeServed(SERVED **pServed, bool bAll)
{
	for(uint uIndex = 0; uIndex < MAX_SERVED; uIndex++)
	{
		int iExitCode;
		if(pServed[uIndex] && (bAll || pServed[uIndex]->bEnded)
			&& WaitThread(pServed[uIndex]->uThread, bAll ? NET_TIMEOUT_MS : WAIT_FOREVER, &iExitCode) != PROCESS_RUNNING)
		{
			delete pServed[uIndex];
			pServed[uIndex] = NULL;
		}
	}
}

//Accepts connections until gStopServer or CTRL+C. Each one gets a thread. Others wait while there are MAX_SERVED.
static int AcceptThread(void *pArgument)
{
	TcpListener *pListener = (TcpListener *)pArgument;
	static SERVED *pServed[MAX_SERVED];
	while(!gStopServer && !Keyboard::KillCommand())
	{
		FreeServed(pServed, false);
		uint uIndex = 0;
		while(uIndex < MAX_SERVED && pServed[uIndex])
		{
			uIndex++;
		}
		if(uIndex == MAX_SERVED)
		{
			Sleep(1);
			continue;
		}
		SERVED *pNew = new SERVED();
		if(!pNew)
		{
			Fail("There is no memory for a connection.");
			break;
		}
		pNew->bEnded = false;
		if(pListener->Accept(&pNew->Connection, 500))
		{
			if(CreateThread(ServeThread, pNew, &pNew->uThread))
			{
				pServed[uIndex] = pNew;
				continue;
			}
			Fail("There is no thread for a connection.");
		}
		delete pNew;
	}
	FreeServed(pServed, true); //They end when the other side closes.
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The other side of the test.

#define ROUND_BYTES		(4u * 1024 * 1024)	//Of one connection that sends.

//One connection of the kind that the worker has. False if something went wrong.
static bool RunConnection(WORKER *pWorker)
{
	TcpConnection Connection;
	pWorker->sStep = "connect";
	pWorker->uStart = GetTickCount();
	if(!Connection.Connect(0x0100007F, NET_PORT, NET_TIMEOUT_MS)) //127.0.0.1
	{
		return false;
	}
	pWorker->uConnections++;
	pWorker->sStep = "send";
	if(Connection.Send(&pWorker->cKind, 1) != 1)
	{
		return false;
	}
	if(pWorker->cKind == 'S')
	{
		bool bWrong = false;
		pWorker->sStep = "receive";
		const ui64 uGot = ReceivePattern(&Connection, ROUND_BYTES, true, &bWrong);
		pWorker->uBytes += uGot;
		return !bWrong && (uGot >= ROUND_BYTES || gStop);
	}
	if(pWorker->cKind == 'R')
	{
		const ui64 uTotal = ROUND_BYTES;
		ui64 uSent = 0, uRight = 0;
		bool bGood = Connection.Send(&uTotal, sizeof(uTotal)) == sizeof(uTotal);
		while(bGood && uSent < uTotal)
		{
			bGood = Connection.Send(gPattern + uSent % PATTERN_BYTES, NET_PIECE) == NET_PIECE;
			uSent += NET_PIECE;
		}
		pWorker->uBytes += uSent;
		pWorker->sStep = bGood ? "answer" : pWorker->sStep;
		return bGood && Connection.ReceiveExact(&uRight, sizeof(uRight), NET_TIMEOUT_MS) && uRight == uTotal;
	}
	const byte uByte = (byte)pWorker->uConnections;
	byte uAnswer = 0;
	if(Connection.Send(&uByte, 1) != 1)
	{
		return false;
	}
	pWorker->sStep = "answer";
	return Connection.ReceiveExact(&uAnswer, 1, NET_TIMEOUT_MS) && uAnswer == uByte;
}

static int WorkerThread(void *pArgument)
{
	WORKER *pWorker = (WORKER *)pArgument;
	while(!gStop)
	{
		if(!RunConnection(pWorker) && !Keyboard::KillCommand())
		{
			char sText[96];
			snprintf(sText, sizeof(sText), "Connection of kind %c, in the step \"%s\" after %u ms.", pWorker->cKind, pWorker->sStep, GetTickCount() - pWorker->uStart);
			Fail(sText);
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void RunTest(uint uSeconds, uint uConnections)
{
	static WORKER Workers[MAX_CONNECTIONS];
	const uint uStart = GetTickCount();
	for(uint uWorker = 0; uWorker < uConnections; uWorker++)
	{
		Workers[uWorker].cKind = "SRE"[uWorker % 3];
		if(!CreateThread(WorkerThread, &Workers[uWorker], &Workers[uWorker].uThread))
		{
			Fail("There is no thread for the test.");
		}
	}
	while(GetTickCount() - uStart < uSeconds * 1000 && !Keyboard::KillCommand())
	{
		Sleep(100);
	}
	gStop = true;
	const uint uTime = GetTickCount() - uStart;

	ui64 uBytes = 0;
	uint uMade = 0;
	for(uint uWorker = 0; uWorker < uConnections; uWorker++)
	{
		int iExitCode;
		if(Workers[uWorker].uThread)
		{
			(void)WaitThread(Workers[uWorker].uThread, WAIT_FOREVER, &iExitCode);
		}
		uBytes += Workers[uWorker].uBytes;
		uMade += Workers[uWorker].uConnections;
	}
	printf("NetStress: %u connections, %u MB, %u MB/s, %u failed.\n", uMade, (uint)(uBytes >> 20), (uint)(uBytes / 1000 / (uTime ? uTime : 1)), gFailed);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[32];
	printf("\n"); //The shell leaves the cursor after the command.
	const bool bWord = NextArgument(&sArguments, sWord, sizeof(sWord));
	const bool bServer = bWord && strnicmp(sWord, "/server", 8) == 0;
	uint uSeconds = (bWord && !bServer) ? (uint)atoi(sWord) : DEFAULT_SECONDS;
	uint uConnections = NextArgument(&sArguments, sWord, sizeof(sWord)) ? (uint)atoi(sWord) : DEFAULT_CONNECTIONS;
	uSeconds = uSeconds ? uSeconds : DEFAULT_SECONDS;
	uConnections = (uConnections < 1) ? 1 : (uConnections > MAX_CONNECTIONS) ? MAX_CONNECTIONS : uConnections;

	gPattern = (byte *)malloc(PATTERN_BYTES + NET_PIECE);
	if(!gPattern)
	{
		printf("There is not enough memory.\n");
		return 1;
	}
	for(uint uByte = 0; uByte < PATTERN_BYTES + NET_PIECE; uByte++)
	{
		gPattern[uByte] = PatternAt(uByte);
	}

	TcpListener Listener;
	if(!Listener.Listen(NET_PORT))
	{
		printf("Port %u can not be used. Is there a network card, or another NetStress?\n", NET_PORT);
		return 1;
	}
	if(bServer)
	{
		printf("Waiting on port %u. CTRL+C stops.\n", NET_PORT);
		(void)AcceptThread(&Listener);
	}
	else{
		uint uThread = 0;
		int iExitCode;
		if(CreateThread(AcceptThread, &Listener, &uThread))
		{
			RunTest(uSeconds, uConnections);
			gStopServer = true;
			(void)WaitThread(uThread, WAIT_FOREVER, &iExitCode);
		}
	}
	gStop = true;
	Listener.Close();
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
