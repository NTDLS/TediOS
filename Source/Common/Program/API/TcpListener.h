////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_TCPLISTENER_H_
#define _API_TCPLISTENER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Waits for TCP connections on a port. Every wait also stops when CTRL+C is pressed.
    An object closes what it holds when it is destroyed, or when the process exits. Make them on the stack, with new,
        or as members, not as globals: a process runs no constructors or destructors of globals.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"
#include "TcpConnection.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TcpListener {
public:
	TcpListener(void);
	~TcpListener(void);

	bool Listen(uint uPort); //Closes the port it listened on.
	void Close(void);
	bool IsOpen(void);

	//Waits for the next connection and puts it in pConnection, closing what that held. False on a timeout or error.
	bool Accept(TcpConnection *pConnection, uint uTimeout);

private:
	//Not copied: two objects would close the same handle.
	TcpListener(const TcpListener &);
	TcpListener &operator=(const TcpListener &);

	uint uHandle; //0 when closed.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
