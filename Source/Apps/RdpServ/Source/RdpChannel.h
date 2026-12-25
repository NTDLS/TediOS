////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPCHANNEL_H_
#define _RDPSERV_RDPCHANNEL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    One of the channels that the client asked for, for messages of any length. They are sent and arrive in pieces: "Channel PDU" in the document
        MS-RDPBCGR.

    What is sent waits in a list, and Update() sends a part of it each time, so that the picture gets its turn. Pieces of two messages are never mixed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "RdpTransport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RdpChannel {
public:
	RdpChannel(RdpTransport *pNewTransport, uint uNewLimit);	//The longest message that it takes from the client.
	~RdpChannel(void);

	bool Open(uint uNewChannel, bool bNewShow);		//False without memory.
	bool IsOpen(void) const { return this->pPacket != NULL; }

	bool Add(const RdpWriter *pMessage);			//A copy of it. False without memory, or if the message did not fit in its writer.
	bool AddOwn(byte *pMessage, uint uBytes);		//The message itself, from malloc(): this frees it, also if it fails.
	bool Update(void);								//False if the client has gone.
	bool HasMore(void) const { return this->pFirst != NULL; }
	uint Waiting(void) const { return this->uWaiting; }		//Bytes

	//A piece from the client. True when it was the last one: then pMessage has the whole message, until the next call.
	bool Receive(RdpReader *pIn, RdpReader *pMessage);

private:
	RdpChannel(const RdpChannel &);
	RdpChannel &operator=(const RdpChannel &);

	typedef struct _tag_Channel_Message {
		struct _tag_Channel_Message *pNext;
		byte *pData;
		uint uBytes;
	} MESSAGE;

	RdpTransport *pTransport;
	uint uChannel;
	bool bShow;					//The client wants to see the pieces, see PIECE_SHOW.
	byte *pPacket;

	MESSAGE *pFirst;
	MESSAGE *pLast;
	uint uSent;					//Of the first one.
	uint uWaiting;

	byte *pIncoming;
	uint uIncoming;
	uint uRoom;
	uint uLimit;
	bool bSkip;					//The rest of this message: it is too long, or there is no memory.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
