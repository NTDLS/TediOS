////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_TCPCONNECTION_H_
#define _API_TCPCONNECTION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A TCP connection, made with Connect() or by TcpListener::Accept(). Every wait also stops when CTRL+C is
        pressed. TlsConnection in Common/Tls is one with encryption.
    An object closes what it holds when it is destroyed, or when the process exits. Make them on the stack, with new,
        or as members, not as globals: a process runs no constructors or destructors of globals.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TcpConnection {
public:
	TcpConnection(void);
	virtual ~TcpConnection(void);

	bool Connect(uint uIp, uint uPort, uint uTimeout); //Closes the connection that was open.
	virtual void Close(void);
	bool IsOpen(void);

	virtual uint Send(const void *pIn, uint uBytes);	//uBytes, or NET_ERROR.
	bool SendText(const char *sText);
	virtual uint Receive(void *pOut, uint uMaxBytes, uint uTimeout); //Bytes, 0 at the end, NET_TIMEOUT, NET_ERROR.

	//Receive() returns what has come so far, which can be less than asked. These wait for all of it: uTimeout is the
	//	longest wait for the next part, WAIT_FOREVER for no limit. False if it ended, failed or the time was up.
	bool ReceiveExact(void *pOut, uint uBytes, uint uTimeout);
	bool ReceiveLine(char *sOut, uint uMaxSize, uint uTimeout);	//Up to "\n", without "\r\n". False if too long.
	bool GetPeer(SYSNETPEER *pOut);

private:
	//Not copied: two objects would close the same handle.
	TcpConnection(const TcpConnection &);
	TcpConnection &operator=(const TcpConnection &);

	friend class TcpListener;
	uint uHandle; //0 when closed.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
