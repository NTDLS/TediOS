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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SerialPort SerialPorts[SERIAL_PORTS];
SerialPort *Serial = &SerialPorts[0];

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

void SerialPort::PutCh(uchar c)
{
	if(!this->bAvailable || this->bOpen)
	{
		return;
	}

	if(c == '\n')
	{
		this->WriteByte('\r');
	}
	else if(c == 196 || c == 205) //Horizontal lines.
	{
		c = '-';
	}
	else if(c > 126)
	{
		c = '?'; //The reader is unlikely to use the characters of the PC.
	}

	this->WriteByte(c);
	this->bLineStart = (c == '\n' || c == '\r');
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::EndLine(void)
{
	if(!this->bLineStart)
	{
		this->PutCh('\n');
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WriteToLog(const char *sText, void *pContext)
{
	while(*sText)
	{
		((SerialPort *)pContext)->PutCh(*sText++);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::Log(const char *sFormat, ...)
{
	if(!this->bAvailable || this->bOpen)
	{
		return;
	}

	va_list args;

	Bkl::Enter(); //The console writes here too, and the system calls for files have no kernel lock.
	this->EndLine();
	WriteToLog("[Kernel] ", this);

	va_start(args, sFormat);
	(void)FormatText(WriteToLog, this, sFormat, args);
	va_end(args);

	this->PutCh('\n');
	Bkl::Leave();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	For processes
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static WAITQUEUE gSerialQueue; //Woken by every interrupt of a serial port.

static void Serial_Handler(struct regs *r)
{
	for(uint uPort = 0; uPort < SERIAL_PORTS; uPort++)
	{
		SerialPorts[uPort].HandleInterrupt();
	}
	Scheduler::WakeAll(&gSerialQueue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Moves everything that was received to the buffer. Interrupts must be disabled.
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
	if(this->bOpen)
	{
		return this->uOwner == CurrentProcessId();
	}

	//The last part of the log must not become a part of what the process sends.
	for(uint uWait = 0; uWait < SERIAL_MAX_WAIT && !(inportb(this->uBase + SERIAL_STATUS) & SERIAL_IS_DONE); uWait++);

	StopInterrupts();
	this->bAvailable = true;
	this->bOpen = true;
	this->uOwner = CurrentProcessId();
	this->uBufferStart = 0;
	this->uBufferCount = 0;
	outportb(this->uBase + SERIAL_FIFO, 0x87); //On, empty, and an interrupt for every 8 bytes.
	IRQ_Install_Handler(this->uInterrupt, Serial_Handler);
	outportb(this->uBase + SERIAL_INTERRUPTS, 0x01); //When something is received.
	StartInterrupts();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SerialPort::Close(void)
{
	if(this->bOpen)
	{
		outportb(this->uBase + SERIAL_INTERRUPTS, 0);
		this->bOpen = false;
		this->bLineStart = true;
	}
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

	StopInterrupts();
	this->HandleInterrupt(); //In case an interrupt got lost.
	while(this->bOpen && uDone < uBytes && this->uBufferCount > 0)
	{
		((byte *)pOut)[uDone++] = this->Buffer[this->uBufferStart];
		this->uBufferStart = (this->uBufferStart + 1) % SERIAL_BUFFER_SIZE;
		this->uBufferCount--;
	}
	StartInterrupts();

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
		StopInterrupts();
		for(uint uPort = 0; uPort < SERIAL_PORTS; uPort++)
		{
			SerialPorts[uPort].HandleInterrupt(); //In case an interrupt got lost.
			bHasData |= (SerialPorts[uPort].IsOpenBy(uProcess) && SerialPorts[uPort].uBufferCount > 0);
		}
		StartInterrupts();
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
