////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _COMRECV_ENTRY_CPP_
#define _COMRECV_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Receives a file from another system over a serial port: "ComRecv [name]". The other system sends it with
        "SendFile.bat". Listens on COM1 and COM2, the first one that receives something is used.

    The file arrives in numbered parts, each with a checksum. This confirms every part, and the sender repeats a part that
        is not confirmed within a second. See "Tools/SendFile" for the other side.

        Part:   0xA5 0x5A, type (1 byte), number (4), size (2), data, CRC-32 of everything after the first 2 bytes (4).
        Types:  'S' = start, the data is the size of the file (4). 'D' = data. 'E' = end. 'C' = the sender gives up.
        Reply:  REPLY_*, and the lowest 7 bits of the number + 0x80. The log of the kernel never contains such bytes.

    The file is only written after all of it has arrived, so a failed transfer does not damage the old version.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PART_HEADER			9
#define PART_MAX_DATA		1024
#define PART_CHECKSUM		4
#define PART_MAX_SIZE		(PART_HEADER + PART_MAX_DATA + PART_CHECKSUM)

#define REPLY_OK			0x86
#define REPLY_SAVED			0x87
#define REPLY_REFUSED		0x98

#define WAIT_TIME			300		//Milliseconds. The rest of a part never takes this long.
#define LOST_TIME			10000	//The sender has disappeared.

#define NO_PORT				0xFFFFFFFFu

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Part_Buffer {
	uint uLength;
	byte Bytes[PART_MAX_SIZE];
} PARTBUFFER, *LPPARTBUFFER;

static PARTBUFFER Ports[SERIAL_PORTS];
static SerialPort *pSerial = NULL; //SERIAL_PORTS of them, owned by ApplicationMain(): a global object would never be closed.

static byte *pFile = NULL;		//NULL if no transfer has started.
static uint uFileSize = 0;
static uint uReceived = 0;
static uint uNextPart = 0;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint GetNumber(const byte *pBytes)
{
	return pBytes[0] | (pBytes[1] << 8) | (pBytes[2] << 16) | (pBytes[3] << 24);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Checksum(const byte *pBytes, uint uCount)
{
	uint uSum = 0xFFFFFFFFu;
	while(uCount--)
	{
		uSum ^= *pBytes++;
		for(int iBit = 0; iBit < 8; iBit++)
		{
			uSum = (uSum >> 1) ^ ((uSum & 1) ? 0xEDB88320u : 0);
		}
	}
	return ~uSum;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Reply(uint uPort, byte uReply, uint uPart)
{
	const byte Bytes[2] = {uReply, (byte)(0x80 | (uPart & 0x7F))};
	pSerial[uPort].Write(Bytes, sizeof(Bytes));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reads what has arrived on a port. Returns true if there is a complete and correct part in its buffer.
static bool ReadPart(uint uPort)
{
	PARTBUFFER *pPort = &Ports[uPort];

	while(true)
	{
		//Read only as much as this part needs, because its size is not known until the header is complete.
		uint uSize = PART_HEADER;
		if(pPort->uLength >= PART_HEADER)
		{
			uSize += (pPort->Bytes[7] | (pPort->Bytes[8] << 8)) + PART_CHECKSUM;
		}

		if(pPort->uLength < uSize)
		{
			const uint uBytes = pSerial[uPort].Read(pPort->Bytes + pPort->uLength, uSize - pPort->uLength);
			if(uBytes == 0)
			{
				return false;
			}
			pPort->uLength += uBytes;
		}

		//Skip everything before the start of a part, and parts that are impossibly large.
		uint uSkip = 0;
		while(uSkip < pPort->uLength
			&& (pPort->Bytes[uSkip] != 0xA5 || (uSkip + 1 < pPort->uLength && pPort->Bytes[uSkip + 1] != 0x5A)))
		{
			uSkip++;
		}
		if(uSkip == 0 && pPort->uLength >= PART_HEADER && (pPort->Bytes[7] | (pPort->Bytes[8] << 8)) > PART_MAX_DATA)
		{
			uSkip = 1;
		}
		if(uSkip > 0)
		{
			pPort->uLength -= uSkip;
			memmove(pPort->Bytes, pPort->Bytes + uSkip, pPort->uLength);
			continue;
		}

		if(uSize > PART_HEADER && pPort->uLength == uSize)
		{
			pPort->uLength = 0; //The contents stay in the buffer until the next call.
			if(Checksum(pPort->Bytes + 2, uSize - 2 - PART_CHECKSUM) == GetNumber(pPort->Bytes + uSize - PART_CHECKSUM))
			{
				return true;
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void StopTransfer(void)
{
	if(pFile)
	{
		free(pFile);
		pFile = NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool SaveFile(const char *sPath)
{
	File Output(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	return Output.IsOpen() && Output.Write(pFile, uFileSize) == uFileSize;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Waits for the file and saves it. Returns false if the user stops it, or if the file can not be saved.
static bool ReceiveFile(const char *sPath)
{
	uint uActivePort = NO_PORT;
	uint uLastTime = 0;

	while(!Keyboard::KillCommand())
	{
		bool bIdle = true;

		for(uint uPort = 0; uPort < SERIAL_PORTS; uPort++)
		{
			if(!pSerial[uPort].IsOpen() || !ReadPart(uPort) || (pFile && uPort != uActivePort))
			{
				continue;
			}
			bIdle = false;
			uLastTime = GetTickCount();

			const byte *pData = Ports[uPort].Bytes + PART_HEADER;
			const byte uType = Ports[uPort].Bytes[2];
			const uint uPart = GetNumber(Ports[uPort].Bytes + 3);
			const uint uSize = Ports[uPort].Bytes[7] | (Ports[uPort].Bytes[8] << 8);

			if(uType == 'S' && uSize == 4)
			{
				//The sender repeats this until it gets a reply, so only start again if parts have already arrived.
				if(!pFile || uNextPart > 1)
				{
					StopTransfer();
					uFileSize = GetNumber(pData);
					if(uFileSize > PROCESS_HEAP_LIMIT - PROCESS_HEAP_ADDRESS || !(pFile = (byte *)malloc(uFileSize + 1)))
					{
						Reply(uPort, REPLY_REFUSED, uPart);
						printf("\nThere is not enough memory for a file of %u bytes.\n", uFileSize);
						return false;
					}
					uActivePort = uPort;
					uReceived = 0;
					uNextPart = 1;
					printf("\nReceiving %u bytes on COM%u...\n", uFileSize, uPort + 1);
				}
				Reply(uPort, REPLY_OK, uPart);
			}
			else if(!pFile)
			{
				continue; //The rest of a transfer that was stopped.
			}
			else if(uType == 'C')
			{
				StopTransfer();
				printf("\nThe sender has stopped. Waiting for the file again...\n");
			}
			else if(uType == 'D' && uPart < uNextPart)
			{
				Reply(uPort, REPLY_OK, uPart); //The previous reply got lost.
			}
			else if(uType == 'D' && uPart == uNextPart && uSize <= uFileSize - uReceived)
			{
				memcpy(pFile + uReceived, pData, uSize);
				uReceived += uSize;
				uNextPart++;
				Reply(uPort, REPLY_OK, uPart);
				printf("%u%%\r", (uFileSize < 0x02000000u) ? (uReceived * 100) / uFileSize : uReceived / (uFileSize / 100));
			}
			else if(uType == 'E' && uPart == uNextPart && uReceived == uFileSize)
			{
				const bool bSaved = SaveFile(sPath);
				for(int iReply = 0; iReply < 3; iReply++) //Nothing is left to repeat it if it gets lost.
				{
					Reply(uPort, bSaved ? REPLY_SAVED : REPLY_REFUSED, uPart);
				}
				if(!bSaved)
				{
					printf("\nFailed to save the file: %s\n", FileSystem::LastErrorText());
				}
				return bSaved;
			}
		}

		if(bIdle)
		{
			const uint uStartTime = GetTickCount();
			SerialPort::Wait(WAIT_TIME);

			if(GetTickCount() - uStartTime >= WAIT_TIME)
			{
				for(uint uPort = 0; uPort < SERIAL_PORTS; uPort++)
				{
					Ports[uPort].uLength = 0; //The rest of this part got lost, do not wait for it.
				}
			}
			if(pFile && GetTickCount() - uLastTime > LOST_TIME)
			{
				StopTransfer();
				printf("\nThe connection was lost. Waiting for the file again...\n");
			}
		}
	}

	if(pFile)
	{
		Reply(uActivePort, REPLY_REFUSED, uNextPart);
	}
	printf("\nStopped, nothing was saved.\n");
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	char sName[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	int iLength = 0;

	const bool bFits = GetFileArgument(sName);
	printf("\n");
	if(!sName[0])
	{
		printf("Save the file as (in the current directory if no path was provided): ");
		if(!Keyboard::GetText(sName, sizeof(sName), &iLength))
		{
			return 1;
		}
		printf("\n");
		if(Trim(sName) == 0)
		{
			return 1;
		}
	}
	if(!bFits || !FullPath(sName, sPath))
	{
		printf("The path is too long.\n");
		return 1;
	}

	//Find out now if the file can be saved, instead of after receiving all of it.
	File Existing;
	if(Existing.Open(sPath, FILE_WRITE))
	{
		Existing.Close();
		printf("%s already exists and will be replaced.\n", sPath);
	}
	else if(FileSystem::LastError() != SFSERROR_NOT_FOUND)
	{
		printf("%s: %s\n", FileSystem::LastErrorText(), sPath);
		return 1;
	}

	SerialPort Serial[SERIAL_PORTS];
	pSerial = Serial;

	printf("Waiting for %s on", sPath);
	bool bHasPort = false;
	for(uint uPort = 0; uPort < SERIAL_PORTS; uPort++)
	{
		if(Serial[uPort].Open(uPort))
		{
			printf("%s COM%u", bHasPort ? " and" : "", uPort + 1);
			bHasPort = true;
		}
	}
	if(!bHasPort)
	{
		printf(" a serial port, but this system has none.\n");
		return 1;
	}
	printf(".\nSend it from the other system with SendFile.bat. Ctrl+C stops.\n");

	Keyboard::KillCommand(false);
	const bool bResult = ReceiveFile(sPath);
	StopTransfer();
	Keyboard::KillCommand(false);

	for(uint uPort = 0; uPort < SERIAL_PORTS; uPort++)
	{
		Serial[uPort].Close();
	}
	if(bResult)
	{
		printf("\nSaved %u bytes in %s\n", uFileSize, sPath);
	}
	return bResult ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
