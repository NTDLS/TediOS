////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_SERIALPORT_H_
#define _API_SERIALPORT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A serial port that is open, to send and receive bytes. Port 0 is COM1, see "Common/SysCall.H".
    An object closes what it holds when it is destroyed, or when the process exits. Make them on the stack, with new,
        or as members, not as globals: a process runs no constructors or destructors of globals.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SerialPort {
public:
	SerialPort(void);
	~SerialPort(void);

	bool Open(uint uPort);	//Returns false if there is no such port. Closes the port that was open.
	void Close(void);
	bool IsOpen(void);
	uint Port(void);		//Which port it is.

	uint Read(void *pOut, uint uBytes);	//Returns the number of bytes, 0 if nothing was received.
	bool Write(const void *pIn, uint uBytes);

	static void Wait(uint uMilliseconds); //Until any open port has received something. Also stops for CTRL+C.

private:
	//Not copied: two objects would close the same handle.
	SerialPort(const SerialPort &);
	SerialPort &operator=(const SerialPort &);

	uint uPort;
	bool bOpen;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
