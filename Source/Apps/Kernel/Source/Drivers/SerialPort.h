////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SERIALPORT_H_
#define _SERIALPORT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The serial ports, at 115,200 bits per second.

    COM1 gets a log, which another system or the emulator can read. It contains all text that is displayed on the screen,
        even in graphics mode, and the messages of Serial->Log(). The log stops while a process has opened the port.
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

	void PutCh(uchar c);
	void EndLine(void); //Only ends the current line if there is text on it.

private:
	void WriteByte(uchar c);

	uint uBase;			//First I/O port.
	uint uInterrupt;
	bool bPresent;		//Is there a port?
	bool bAvailable;	//False if it stopped working.
	bool bOpen;			//Used by a process.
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
