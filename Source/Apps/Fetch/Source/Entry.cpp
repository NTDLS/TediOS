////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FETCH_ENTRY_CPP_
#define _FETCH_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Gets a web page or file over HTTP or HTTPS: "FETCH https://name[:port]/path [file]". Displays it on the screen, or saves it
        in a file. Without "https://" it is plain HTTP.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/Tls/TlsConnection.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONNECT_TIMEOUT		5000
#define SECURE_TIMEOUT		15000	//Also for agreeing on the keys.
#define RECEIVE_TIMEOUT		15000
#define MAX_HEADERS			65536
#define NO_LENGTH			0xFFFFFFFFu

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//*pSecure is whether it is HTTPS.
static bool SplitUrl(const char *sUrl, bool *pSecure, char *sHost, uint *pPort, char *sPath)
{
	*pSecure = strnicmp(sUrl, "https://", 8) == 0;
	if(*pSecure)
	{
		sUrl += 8;
	}
	else if(strnicmp(sUrl, "http://", 7) == 0)
	{
		sUrl += 7;
	}
	uint uLength = 0;
	while(*sUrl && *sUrl != '/' && *sUrl != ':' && uLength < 255)
	{
		sHost[uLength++] = *sUrl++;
	}
	sHost[uLength] = '\0';
	*pPort = *pSecure ? 443 : 80;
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

//The value of Content-Length, or NO_LENGTH: then the end of the connection is the end of the page.
static uint GetLength(const char *sHeaders)
{
	static const char sName[] = "\nContent-Length:";
	for(; *sHeaders; sHeaders++)
	{
		if(strnicmp(sHeaders, sName, sizeof(sName) - 1) == 0)
		{
			for(sHeaders += sizeof(sName) - 1; *sHeaders == ' '; sHeaders++);
			return isdigit(*sHeaders) ? (uint)atoi(sHeaders) : NO_LENGTH;
		}
	}
	return NO_LENGTH;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	char sUrl[512], sHost[256], sPath[512], sFile[APPLICATION_MAX_PATH];
	uint uPort;
	bool bSecure;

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
	if(!SplitUrl(sUrl, &bSecure, sHost, &uPort, sPath))
	{
		printf("Usage: FETCH [http://|https://]name[:port]/path [file]\n");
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

	TcpConnection Plain;
	TlsConnection Secure;
	TcpConnection *pConnection = bSecure ? &Secure : &Plain;
	if(bSecure)
	{
		if(!Secure.Connect(sHost, uIp, uPort, SECURE_TIMEOUT))
		{
			printf("Could not connect. %s\n", Secure.ErrorText());
			return 1;
		}
		printf("Encrypted with %s, %s\n", Secure.Version(), Secure.Cipher());
	}
	else if(!Plain.Connect(uIp, uPort, CONNECT_TIMEOUT))
	{
		printf("Could not connect.\n");
		return 1;
	}

	char sRequest[1024];
	snprintf(sRequest, sizeof(sRequest), "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: TediOS-Fetch\r\nConnection: close\r\n\r\n",
		sPath, sHost);
	if(!pConnection->SendText(sRequest))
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
	uint uTotal = NO_LENGTH;
	int iResult = 0;
	while(true)
	{
		if(bInBody && uBody >= uTotal)
		{
			break; //Some servers do not close the connection.
		}
		const uint uBytes = pConnection->Receive(sBuffer, sizeof(sBuffer) - 1, RECEIVE_TIMEOUT);
		if(uBytes == 0)
		{
			if(!bInBody || (uTotal != NO_LENGTH && uBody < uTotal))
			{
				printf("\nThe server closed the connection before everything was there.\n");
				iResult = 1;
			}
			break;
		}
		if(uBytes == NET_ERROR && bInBody && uTotal == NO_LENGTH && Secure.WasCutOff())
		{
			printf("\nThe server did not say that this was all, so there can be more.\n");
			break;
		}
		if(uBytes == NET_ERROR || uBytes == NET_TIMEOUT)
		{
			printf("\nThe connection %s. %s\n", Keyboard::KillCommand() ? "was cancelled" : "failed", Secure.ErrorText());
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
				uTotal = GetLength(sHeaders);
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

	pConnection->Close();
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
