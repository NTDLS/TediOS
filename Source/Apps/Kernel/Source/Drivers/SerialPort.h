////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SERIALPORT_H_
#define _SERIALPORT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The serial ports, at 115,200 bits per second.

    COM1 gets a log, which another system or the emulator can read. It contains all text that is displayed on the screen,
        even in graphics mode, and the messages of Serial->Log(). The log stops while a process has opened the port.
    A character takes 87 microseconds, so nobody waits for the port: the text goes to a buffer, and the "Log" thread writes that to the
        port. Only when the buffer is full, before that thread runs, and on the blue screen, whoever writes sends it itself.
    One spin lock covers both ports and the buffer. Code with any other lock may write to the log, also interrupt handlers.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SERIAL_BUFFER_SIZE	4096 //Received bytes that have not been read yet, must be a power of 2.

class SerialPort {
public:
	bool Initialize(uint uPort); //0 is COM1. Returns false if there is no port. The other functions do nothing in that case.

	//For processes: a port belongs to the process that opened it, the others can not use it until it is closed.
	bool Open(void);
	void Close(void);
	uint Read(void *pOut, uint uBytes); //Returns the number of bytes read, does not wait.
	bool Write(const void *pIn, uint uBytes);
	static void WaitForData(uint uMilliseconds); //On any port of this process. Also stops for CTRL+C.
	static void CloseAll(uint uProcess);	//Those of one process, or ALL_PROCESSES.
	bool IsOpenBy(uint uProcess) { return this->bOpen && this->uOwner == uProcess; }

	void HandleInterrupt(void);

	//Writes a line to only the log. The text can have up to 1,023 characters.
	void Log(const char *sFormat, ...) __attribute__((format(printf, 2, 3)));

	//The text of a console, for the log. It says first which console it is, if that changed.
	void WriteConsole(uint uConsole, const char *pText, uint uLength);
	void EndLine(void); //Only ends the current line if there is text on it.

	static bool StartLog(void);	//The thread, after the scheduler.
	void Flush(void);			//Returns when all of the log is sent. Before the system turns off.

private:
	void WriteByte(uchar c);
	bool Pump(void);
	void Drain(void);
	void Add(byte uByte, uint *pFlags);
	void AddCh(uchar c, uint *pFlags);
	void AddText(const char *pText, uint uLength, uint *pFlags);
	void Finish(uint uFlags);
	static void LogThread(void *pArgument);

	uint uBase;			//First I/O port.
	uint uFifo;			//Bytes that it takes at once.
	uint uInterrupt;
	bool bPresent;		//Is there a port?
	bool bAvailable;	//False if it stopped working.
	volatile bool bOpen; //Used by a process.
	uint uOwner;		//That process.
	bool bLineStart;

	byte Buffer[SERIAL_BUFFER_SIZE];
	volatile uint uBufferStart;
	volatile uint uBufferCount;
};

#define ALL_PROCESSES	0xFFFFFFFFu

extern SerialPort SerialPorts[SERIAL_PORTS];
extern SerialPort *Serial; //COM1, for the log.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
