////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPTRANSPORT_H_
#define _RDPSERV_RDPTRANSPORT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The lowest layers of RDP: the first question of a client, then the encryption, and then packets of two kinds:

        Normal ones     TPKT and X.224 around a message of T.125 (MCS), which has a channel. 1003 is that of RDP itself.
        Fast ones       Only a byte and a length before the data: for the picture, and for the keys and the mouse.

    Only TLS is spoken: not the old encryption of RDP itself, which is not safe, and not NLA, where Windows checks the password before.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Tls/TlsConnection.h"
#include "RdpPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RDP_MAX_PACKET		65536
#define RDP_CHANNEL			1003	//Of RDP itself. The ones that the client asks for come after it.
#define RDP_SERVER_USER		1002
#define RDP_SHARE			0x000103EA	//The number of the one session that a connection has.

//The channels of the client have messages in pieces, each with a header of its own: "Channel PDU Header".
#define PIECE_FIRST			0x0001
#define PIECE_LAST			0x0002
#define PIECE_SHOW			0x0010	//For a client that wants to see the pieces.
#define PIECE_COMPRESSED	0x00200000

//What Receive() returns.
#define RDP_NOTHING			0		//The time is up.
#define RDP_PACKET			1		//A message of T.125.
#define RDP_FAST_PACKET		2
#define RDP_CLOSED			3		//Or an error, see Error().

class RdpTransport {
public:
	RdpTransport(void);
	~RdpTransport(void);

	bool Open(const TlsCertificate *pCertificate, uint uTimeout);	//The first question, and the encryption.
	void Close(void);
	void Abort(void) { this->Connection.TcpConnection::Close(); }	//From another thread: what waits for the client fails.

	//What it gives is valid until the next call. pFirst gets the first byte of a fast packet, which is not in it any more.
	uint Receive(RdpReader *pOut, byte *pFirst, uint uTimeout);
	bool Send(const RdpWriter *pPacket);

	//A normal packet: Begin...(), write, End...(), and then Send().
	static void Begin(RdpWriter *pWriter);
	static void End(RdpWriter *pWriter);
	static void BeginData(RdpWriter *pWriter, uint uChannel);	//With data for a channel.
	static void EndData(RdpWriter *pWriter);
	static void BeginPiece(RdpWriter *pWriter, uint uChannel, uint uTotal, uint uFlags);	//The same, for the channels of the client.

	uint Protocols(void) const { return this->uProtocols; }		//What the client asked for: it wants to hear that again.
	const char *Error(void) const { return this->sError; }		//"" if the client just went away.

	TlsConnection Connection;

private:
	bool Fail(const char *sText);
	bool ReceiveRaw(byte *pOut, uint uBytes, uint uStarted, uint uTimeout);
	uint Take(RdpReader *pOut, byte *pFirst);

	byte *pBuffer;		//RDP_MAX_PACKET bytes. What came of the next packets, and before that the last one that was given.
	uint uUsed;
	uint uTaken;		//Of that last one.
	uint uProtocols;
	char sError[TLS_ERROR_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
