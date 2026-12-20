////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PACKETS_PACKETCONNECTION_H_
#define _PACKETS_PACKETCONNECTION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PacketConnection: a TCP connection that sends and receives whole packets, so the application never has to find where
        a message ends. Each packet is PACKET_HEADER_SIZE bytes of header and then its data, see Packet.h.

            PacketConnection Server;
            if(Server.Connect(uIp, 2424, 5000))
            {
                Packet Ask(MSG_HELLO);
                Server.Send(&Ask);
                Packet Answer;
                if(Server.Receive(&Answer, 10000)) ...
            }

    A packet with more data than MaxSize() is not taken: the connection is closed instead, so a bad peer can not make
        the application use all of its memory. Every wait also stops when CTRL+C is pressed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Packet.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PACKET_DATA_TIMEOUT	30000	//The longest wait for the rest of a packet, once its header came.

class PacketConnection {
public:
	PacketConnection(void);
	~PacketConnection(void);

	bool Connect(uint uIp, uint uPort, uint uTimeout);
	void Close(void) { this->Tcp.Close(); }
	bool IsOpen(void) { return this->Tcp.IsOpen(); }
	bool GetPeer(SYSNETPEER *pOut) { return this->Tcp.GetPeer(pOut); }

	bool Send(Packet *pPacket);
	//Waits up to uTimeout for the next packet (WAIT_FOREVER for no limit), then for the rest of it. False if the time
	//	was up, the connection ended or failed, or the packet was too large; the last two close it.
	bool Receive(Packet *pPacket, uint uTimeout);
	bool TimedOut(void) { return this->bTimedOut; }		//Why the last Receive() failed: the connection is still good.

	void SetMaxSize(uint uBytes) { this->uMaxSize = uBytes; }
	uint MaxSize(void) { return this->uMaxSize; }

	TcpConnection Tcp;	//For PacketServer, which accepts into it.

private:
	PacketConnection(const PacketConnection &);
	PacketConnection &operator=(const PacketConnection &);

	uint uMaxSize;
	bool bTimedOut;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
