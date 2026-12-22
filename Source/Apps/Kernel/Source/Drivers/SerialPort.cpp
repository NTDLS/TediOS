////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SERIALPORT_CPP_
#define _SERIALPORT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The serial ports, see "SerialPort.h". The log does not use interrupts, so that it works from the very start and while
    the kernel is crashing. Processes need them to not lose anything that is received.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/VAList.H"

#include "Keyboard.h"
#include "SerialPort.h"
#include "Timer.H"

#include "../Core/IRQ.H"
#include "../Core/Loader.H"
#include "../Core/Locks.h"
#include "../Core/Ports.h"
#include "../Core/Scheduler.h"
#include "../Core/System.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Registers, relative to the first I/O port:
#define SERIAL_DATA			0
#define SERIAL_INTERRUPTS	1
#define SERIAL_FIFO			2
#define SERIAL_LINE			3
#define SERIAL_MODEM		4
#define SERIAL_STATUS		5

//Bits of SERIAL_STATUS:
#define SERIAL_HAS_DATA		0x01
#define SERIAL_CAN_WRITE	0x20
#define SERIAL_IS_DONE		0x40	//Everything has been sent.

#define SERIAL_DIVISOR		1		//115,200 bits per second.
#define SERIAL_MAX_WAIT		100000	//Times to check the status before giving up. One character takes 87 microseconds.
#define SERIAL_MAX_STALL	1000	//Milliseconds that the thread waits for a port that takes nothing.
#define SERIAL_FIFO_BYTES	16		//That a port with a FIFO takes, once it is empty.

#define LOG_SIZE			65536	//Text of the log that was not sent yet, must be a power of 2.
#define LOG_STACK_SIZE		8192
#define LOG_MAX_LINE		1024
#define NO_CONSOLE			0xFFFFFFFFu

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SerialPort SerialPorts[SERIAL_PORTS];
SerialPort *Serial = &SerialPorts[0];

static SPINLOCK gPortLock;			//For everything in this file. Nothing else is locked with it.
static byte gLog[LOG_SIZE];			//A circle, for COM1.
static uint gLogFirst;
static uint gLogCount;
static uint gLogConsole;			//The console that wrote to the log last.
static WAITQUEUE gLogQueue;			//Woken when there is something in the log again.
static volatile bool gLogRuns;		//The thread sends it.

static uint LockPorts(void)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gPortLock);
	return uFlags;
}

static void UnlockPorts(uint uFlags)
{
	Spin_Release(&gPortLock);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SerialPort::Initialize(uint uPort)
{
	this->uBase = uPort ? 0x2F8 : 0x3F8;
	this->uInterrupt = uPort ? 3 : 4;
	this->bLineStart = true;

	outportb(this->uBase + SERIAL_INTERRUPTS, 0);
	outportb(this->uBase + SERIAL_LINE, 0x80); //The next two registers are the speed.
	outportb(this->uBase + SERIAL_DATA, SERIAL_DIVISOR & 0xFF);
	outportb(this->uBase + SERIAL_INTERRUPTS, SERIAL_DIVISOR >> 8);
	outportb(this->uBase + SERIAL_LINE, 0x03); //8 bits, no parity, 1 stop bit.
	outportb(this->uBase + SERIAL_FIFO, 0xC7); //On, and empty.
	this->uFifo = ((inportb(this->uBase + SERIAL_FIFO) & 0xC0) == 0xC0) ? SERIAL_FIFO_BYTES : 1;

	//Have the port send a byte to itself, to find out if there is one.
	outportb(this->uBase + SERIAL_MODEM, 0x1E);
	outportb(this->uBase + SERIAL_DATA, 0xAE);

	this->bAvailable = false;
	for(uint uWait = 0; uWait < SERIAL_MAX_WAIT && !this->bAvailable; uWait++)
	{
		const byte uStatus = inportb(this->uBase + SERIAL_STATUS);
		if(uStatus == 0xFF)
		{
			break; //Nothing at this address.
		}
		if(uStatus & SERIAL_HAS_DATA)
		{
			if(inportb(this->uBase + SERIAL_DATA) != 0xAE)
			{
				break;
			}
			this->bAvailable = true;
		}
	}

	outportb(this->uBase + SERIAL_MODEM, 0x0B); //Normal operation, ready to send, with interrupts.
	this->bPresent = this->bAvailable;
	return this->bPresent;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::WriteByte(uchar c)
{
	for(uint uWait = 0; !(inportb(this->uBase + SERIAL_STATUS) & SERIAL_CAN_WRITE); uWait++)
	{
		if(uWait == SERIAL_MAX_WAIT)
		{
			this->bAvailable = false; //Never let this stop the system.
			return;
		}
	}
	outportb(this->uBase + SERIAL_DATA, c);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Sends the next bytes of the log if the port can take some. gPortLock must be held. Returns false if it can not.
bool SerialPort::Pump(void)
{
	if(!(inportb(this->uBase + SERIAL_STATUS) & SERIAL_CAN_WRITE))
	{
		return false;
	}
	for(uint uByte = 0; uByte < this->uFifo && gLogCount > 0; uByte++)
	{
		outportb(this->uBase + SERIAL_DATA, gLog[gLogFirst]);
		gLogFirst = (gLogFirst + 1) % LOG_SIZE;
		gLogCount--;
	}
	return true;
}

//Sends all of the log, and waits for it. gPortLock must be held.
void SerialPort::Drain(void)
{
	uint uWait = 0;
	while(gLogCount > 0)
	{
		uWait = this->Pump() ? 0 : uWait + 1;
		if(uWait == SERIAL_MAX_WAIT)
		{
			this->bAvailable = false; //Never let this stop the system.
			gLogCount = 0;
		}
	}
}

//Puts a byte in the log. When that is full, this sends the oldest ones first, and lets others have the lock in between.
void SerialPort::Add(byte uByte, uint *pFlags)
{
	for(uint uWait = 0; gLogCount == LOG_SIZE; uWait++)
	{
		if(this->Pump())
		{
			uWait = 0;
		}
		else if(uWait == SERIAL_MAX_WAIT)
		{
			this->bAvailable = false;
			gLogCount = 0;
		}
		else{
			UnlockPorts(*pFlags);
			*pFlags = LockPorts();
		}
	}
	gLog[(gLogFirst + gLogCount) % LOG_SIZE] = uByte;
	gLogCount++;
}

void SerialPort::AddCh(uchar c, uint *pFlags)
{
	if(c == '\n')
	{
		this->Add('\r', pFlags);
	}
	else if(c == 196 || c == 205) //Horizontal lines.
	{
		c = '-';
	}
	else if(c > 126)
	{
		c = '?'; //The reader is unlikely to use the characters of the PC.
	}

	this->Add(c, pFlags);
	this->bLineStart = (c == '\n' || c == '\r');
}

void SerialPort::AddText(const char *pText, uint uLength, uint *pFlags)
{
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		this->AddCh(pText[uChar], pFlags);
	}
}

//After something was added: gives the lock back, and has it sent.
void SerialPort::Finish(uint uFlags)
{
	const bool bDirect = !gLogRuns || Locks_InPanic();
	if(bDirect)
	{
		this->Drain();
	}
	UnlockPorts(uFlags);
	if(!bDirect)
	{
		Scheduler::WakeAll(&gLogQueue);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::EndLine(void)
{
	if(this->bLineStart || !this->bAvailable || this->bOpen)
	{
		return;
	}
	uint uFlags = LockPorts();
	if(!this->bLineStart)
	{
		this->AddCh('\n', &uFlags);
	}
	this->Finish(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::WriteConsole(uint uConsole, const char *pText, uint uLength)
{
	if(!this->bAvailable || this->bOpen)
	{
		return;
	}
	uint uFlags = LockPorts();
	if(uConsole != gLogConsole)
	{
		gLogConsole = uConsole;
		if(!this->bLineStart)
		{
			this->AddCh('\n', &uFlags);
		}
		char sName[40];
		snprintf(sName, sizeof(sName), "[Kernel] [Console %u]\n", uConsole);
		this->AddText(sName, strlen(sName), &uFlags);
	}
	this->AddText(pText, uLength, &uFlags);
	this->Finish(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A line that is being put together.
typedef struct _tag_Log_Line {
	uint uLength;
	char sText[LOG_MAX_LINE];
} LOGLINE;

static void WriteToLine(const char *sText, void *pContext)
{
	LOGLINE *pLine = (LOGLINE *)pContext;
	while(*sText && pLine->uLength < LOG_MAX_LINE)
	{
		pLine->sText[pLine->uLength++] = *sText++;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::Log(const char *sFormat, ...)
{
	if(!this->bAvailable || this->bOpen)
	{
		return;
	}

	LOGLINE Line;
	Line.uLength = 0;
	va_list args;
	va_start(args, sFormat);
	(void)FormatText(WriteToLine, &Line, sFormat, args);
	va_end(args);

	uint uFlags = LockPorts();
	if(!this->bLineStart)
	{
		this->AddCh('\n', &uFlags);
	}
	this->AddText("[Kernel] ", 9, &uFlags);
	this->AddText(Line.sText, Line.uLength, &uFlags);
	this->AddCh('\n', &uFlags);
	this->Finish(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::Flush(void)
{
	const uint uFlags = LockPorts();
	if(this->bAvailable && !this->bOpen)
	{
		this->Drain();
		for(uint uWait = 0; uWait < SERIAL_MAX_WAIT && !(inportb(this->uBase + SERIAL_STATUS) & SERIAL_IS_DONE); uWait++);
	}
	UnlockPorts(uFlags);
}

//Sends the log. While the port is busy, it looks again every millisecond: that is about the time of one FIFO.
void SerialPort::LogThread(void *pArgument)
{
	(void)Bkl::ReleaseAll();
	uint uLastSent = GetTickCount();
	for(;;)
	{
		const uint uSeen = gLogQueue.uGeneration;
		const uint uFlags = LockPorts();
		const bool bEmpty = gLogCount == 0;
		const bool bSent = !bEmpty && Serial->Pump();
		if(bEmpty || bSent)
		{
			uLastSent = GetTickCount();
		}
		else if(GetTickCount() - uLastSent > SERIAL_MAX_STALL)
		{
			Serial->bAvailable = false;
			gLogCount = 0;
		}
		UnlockPorts(uFlags);

		if(bEmpty)
		{
			(void)Scheduler::Wait(&gLogQueue, uSeen, WAIT_FOREVER, false);
		}
		else if(bSent)
		{
			Scheduler::GiveWay();
		}
		else{
			(void)Scheduler::Sleep(1, false);
		}
	}
}

bool SerialPort::StartLog(void)
{
	gLogRuns = Scheduler::CreateThread("Log", LogThread, NULL, LOG_STACK_SIZE) != NULL;
	return gLogRuns;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	For processes
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static WAITQUEUE gSerialQueue; //Woken by every interrupt of a serial port.

static void Serial_Handler(struct regs *r)
{
	const uint uFlags = LockPorts();
	for(uint uPort = 0; uPort < SERIAL_PORTS; uPort++)
	{
		SerialPorts[uPort].HandleInterrupt();
	}
	UnlockPorts(uFlags);
	Scheduler::WakeAll(&gSerialQueue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Moves everything that was received to the buffer. gPortLock must be held.
void SerialPort::HandleInterrupt(void)
{
	while(this->bOpen && (inportb(this->uBase + SERIAL_STATUS) & SERIAL_HAS_DATA))
	{
		const byte uByte = inportb(this->uBase + SERIAL_DATA);
		if(this->uBufferCount < SERIAL_BUFFER_SIZE)
		{
			this->Buffer[(this->uBufferStart + this->uBufferCount) % SERIAL_BUFFER_SIZE] = uByte;
			this->uBufferCount++;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SerialPort::Open(void)
{
	if(!this->bPresent)
	{
		return false;
	}
	if(!this->bOpen)
	{
		this->Flush(); //The last part of the log must not become a part of what the process sends.
		Bkl::Enter(); //For what it changes in the I/O APIC. It writes to the log, so not with the lock below.
		IRQ_Install_Handler(this->uInterrupt, "Serial port", Serial_Handler, false);
		Bkl::Leave();
	}

	const uint uFlags = LockPorts();
	if(this->bOpen)
	{
		const bool bMine = this->uOwner == CurrentProcessId();
		UnlockPorts(uFlags);
		return bMine;
	}
	if(this == Serial)
	{
		gLogCount = 0;
	}
	this->bAvailable = true;
	this->bOpen = true;
	this->uOwner = CurrentProcessId();
	this->uBufferStart = 0;
	this->uBufferCount = 0;
	outportb(this->uBase + SERIAL_FIFO, 0x87); //On, empty, and an interrupt for every 8 bytes.
	outportb(this->uBase + SERIAL_INTERRUPTS, 0x01); //When something is received.
	UnlockPorts(uFlags);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::Close(void)
{
	const uint uFlags = LockPorts();
	if(this->bOpen)
	{
		outportb(this->uBase + SERIAL_INTERRUPTS, 0);
		this->bLineStart = true;
		this->bOpen = false;
	}
	UnlockPorts(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::CloseAll(uint uProcess)
{
	for(uint uPort = 0; uPort < SERIAL_PORTS; uPort++)
	{
		if(uProcess == ALL_PROCESSES || SerialPorts[uPort].uOwner == uProcess)
		{
			SerialPorts[uPort].Close();
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint SerialPort::Read(void *pOut, uint uBytes)
{
	uint uDone = 0;
	uint uPart;
	do {
		//Through a copy: the memory of the process must not be used with a spin lock, it can cause a page fault.
		byte Part[256];
		uPart = 0;
		const uint uFlags = LockPorts();
		this->HandleInterrupt(); //In case an interrupt got lost.
		while(this->bOpen && uPart < sizeof(Part) && uDone + uPart < uBytes && this->uBufferCount > 0)
		{
			Part[uPart++] = this->Buffer[this->uBufferStart];
			this->uBufferStart = (this->uBufferStart + 1) % SERIAL_BUFFER_SIZE;
			this->uBufferCount--;
		}
		UnlockPorts(uFlags);
		memcpy((byte *)pOut + uDone, Part, uPart);
		uDone += uPart;
	} while(uPart > 0 && uDone < uBytes);
	return uDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SerialPort::Write(const void *pIn, uint uBytes)
{
	for(uint uByte = 0; uByte < uBytes && this->bOpen && this->bAvailable; uByte++)
	{
		this->WriteByte(((const byte *)pIn)[uByte]);
	}
	return this->bOpen && this->bAvailable;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::WaitForData(uint uMilliseconds)
{
	const uint uStart = GetTickCount();
	const uint uProcess = CurrentProcessId();
	while(!KBD->KillCommand() && !CurrentProcess()->bKilled && GetTickCount() - uStart < uMilliseconds)
	{
		const uint uSeen = gSerialQueue.uGeneration;
		bool bHasData = false;
		const uint uFlags = LockPorts();
		for(uint uPort = 0; uPort < SERIAL_PORTS; uPort++)
		{
			SerialPorts[uPort].HandleInterrupt(); //In case an interrupt got lost.
			bHasData |= (SerialPorts[uPort].IsOpenBy(uProcess) && SerialPorts[uPort].uBufferCount > 0);
		}
		UnlockPorts(uFlags);
		if(bHasData)
		{
			break;
		}

		//At most 10 milliseconds at a time, for an interrupt that gets lost.
		const uint uLeft = uMilliseconds - (GetTickCount() - uStart);
		(void)Scheduler::Wait(&gSerialQueue, uSeen, (uLeft < 10) ? uLeft : 10, true);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
