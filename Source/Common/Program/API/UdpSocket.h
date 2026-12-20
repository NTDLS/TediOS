////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_UDPSOCKET_H_
#define _API_UDPSOCKET_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A UDP port, to send and receive datagrams. Every wait also stops when CTRL+C is pressed.
    An object closes what it holds when it is destroyed, or when the process exits. Make them on the stack, with new,
        or as members, not as globals: a process runs no constructors or destructors of globals.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class UdpSocket {
public:
	UdpSocket(void);
	~UdpSocket(void);

	bool Open(uint uPort); //A port of 0 picks a free one. Closes the port that was open.
	void Close(void);
	bool IsOpen(void);

	uint Send(uint uIp, uint uPort, const void *pIn, uint uBytes); //uBytes, NET_TIMEOUT or NET_ERROR.
	uint Receive(void *pOut, uint uMaxBytes, uint uTimeout, SYSNETPEER *pFrom); //Bytes of one datagram. pFrom can be NULL.
	bool GetPeer(SYSNETPEER *pOut); //The local port, and the sender of the last datagram.

private:
	//Not copied: two objects would close the same handle.
	UdpSocket(const UdpSocket &);
	UdpSocket &operator=(const UdpSocket &);

	uint uHandle; //0 when closed.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
