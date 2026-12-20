////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FETCH_ENTRY_CPP_
#define _FETCH_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Gets a web page or file over HTTP: "FETCH http://name[:port]/path [file]". Displays it on the screen, or saves it in a
        file. Only plain HTTP: HTTPS needs encryption that TediOS does not have.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONNECT_TIMEOUT		5000
#define RECEIVE_TIMEOUT		15000
#define MAX_HEADERS			8192

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool SplitUrl(const char *sUrl, char *sHost, uint *pPort, char *sPath)
{
	if(!strncmp(sUrl, "http://", 7) || !strncmp(sUrl, "HTTP://", 7))
	{
		sUrl += 7;
	}
	uint uLength = 0;
	while(*sUrl && *sUrl != '/' && *sUrl != ':' && uLength < 255)
	{
		sHost[uLength++] = *sUrl++;
	}
	sHost[uLength] = '\0';
	*pPort = 80;
	if(*sUrl == ':')
	{
		*pPort = atoi(++sUrl);
		while(*sUrl >= '0' && *sUrl <= '9')
		{
			sUrl++;
		}
	}
	strncpy(sPath, *sUrl ? sUrl : "/", 511);
	sPath[511] = '\0';
	return uLength > 0 && *pPort > 0 && *pPort < 65536 && sPath[0] == '/';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	char sUrl[512], sHost[256], sPath[512], sFile[APPLICATION_MAX_PATH];
	uint uPort;

	//The URL, and maybe a file name.
	const char *sArguments = GetArguments();
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	uint uLength = 0;
	while(*sArguments && *sArguments != ' ' && uLength < sizeof(sUrl) - 1)
	{
		sUrl[uLength++] = *sArguments++;
	}
	sUrl[uLength] = '\0';
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	const bool bSave = (*sArguments != '\0');
	if(bSave && !FullPath(sArguments, sFile))
	{
		printf("The file name is too long.\n");
		return 1;
	}
	if(!SplitUrl(sUrl, sHost, &uPort, sPath))
	{
		printf("Usage: FETCH http://name[:port]/path [file]\n");
		return 1;
	}

	Keyboard::KillCommand(false);
	uint uIp;
	if(!Network::Resolve(sHost, &uIp))
	{
		printf("Could not find %s.\n", sHost);
		return 1;
	}
	char sIp[IP_TEXT_SIZE];
	Network::FormatIp(uIp, sIp);
	printf("Connecting to %s [%s] port %u...\n", sHost, sIp, uPort);

	TcpConnection Connection;
	if(!Connection.Connect(uIp, uPort, CONNECT_TIMEOUT))
	{
		printf("Could not connect.\n");
		return 1;
	}

	char sRequest[1024];
	snprintf(sRequest, sizeof(sRequest), "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: TediOS-Fetch\r\nConnection: close\r\n\r\n",
		sPath, sHost);
	if(!Connection.SendText(sRequest))
	{
		printf("Could not send the request.\n");
		return 1;
	}

	//Everything comes until the server closes the connection. The headers end with an empty line.
	File Output;
	if(bSave && !Output.Open(sFile, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		printf("Could not create %s: %s\n", sFile, FileSystem::LastErrorText());
		return 1;
	}

	static char sBuffer[4097];
	static char sHeaders[MAX_HEADERS];
	uint uHeaderLength = 0;
	bool bInBody = false;
	uint uBody = 0;
	int iResult = 0;
	while(true)
	{
		const uint uBytes = Connection.Receive(sBuffer, sizeof(sBuffer) - 1, RECEIVE_TIMEOUT);
		if(uBytes == 0)
		{
			break;
		}
		if(uBytes == NET_ERROR || uBytes == NET_TIMEOUT)
		{
			printf("\nThe connection %s.\n", Keyboard::KillCommand() ? "was cancelled" : "failed");
			iResult = 1;
			break;
		}

		uint uStart = 0;
		if(!bInBody)
		{
			//Collect the headers, then display the first line: the status.
			for(; uStart < uBytes && !bInBody; uStart++)
			{
				if(uHeaderLength < MAX_HEADERS - 1)
				{
					sHeaders[uHeaderLength++] = sBuffer[uStart];
				}
				bInBody = uHeaderLength >= 4 && !strncmp(sHeaders + uHeaderLength - 4, "\r\n\r\n", 4);
			}
			if(bInBody)
			{
				sHeaders[uHeaderLength] = '\0';
				for(uint uChar = 0; sHeaders[uChar]; uChar++)
				{
					if(sHeaders[uChar] == '\r')
					{
						sHeaders[uChar] = '\0';
						break;
					}
				}
				printf("%s\n", sHeaders);
			}
		}

		if(bInBody && uStart < uBytes)
		{
			uBody += uBytes - uStart;
			if(bSave)
			{
				if(Output.Write(sBuffer + uStart, uBytes - uStart) != uBytes - uStart)
				{
					printf("Could not write %s: %s\n", sFile, FileSystem::LastErrorText());
					iResult = 1;
					break;
				}
			}
			else{
				sBuffer[uBytes] = '\0';
				for(uint uChar = uStart; uChar < uBytes; uChar++)
				{
					const char c = sBuffer[uChar];
					if(c != '\r' && (c >= ' ' || c == '\n' || c == '\t'))
					{
						printf("%c", c);
					}
				}
			}
		}
	}

	Connection.Close();
	if(Output.IsOpen())
	{
		Output.Close();
		if(!iResult)
		{
			printf("Saved %u bytes in %s\n", uBody, sFile);
		}
	}
	else{
		printf("\n");
	}
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
