////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPSOUND_H_
#define _RDPSERV_RDPSOUND_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What TediOS plays, for the speakers of the client: the channel "rdpsnd" of the document MS-RDPEA. The samples are sent as they are, in blocks, and
        the client says when it has each one.

    The client plays a block at once when it has nothing else. So that a late one does not make a hole, sound starts with a bit of silence: that is
        how much later than TediOS the client is. When it falls behind, some sound is left out.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "RdpTransport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SOUND_CHANNEL		"rdpsnd"	//Its name.
#define SOUND_MESSAGE		4096		//The largest one from a client that is read.
#define SOUND_BLOCKS		256			//The number of a block is a byte.

class RdpServer;
class RdpSession;

class RdpSound {
public:
	RdpSound(RdpTransport *pNewTransport);
	~RdpSound(void);

	bool Start(uint uNewChannel, bool bNewShow);	//When somebody has logged in, not before. False without memory, or if the client has gone.
	bool Receive(RdpReader *pIn);					//A piece of a message from the client. False if the client has gone.
	bool Update(RdpServer *pServer, const RdpSession *pSession);	//Sends what was played since the last time. The same.

private:
	//Not copied: two objects would free the same samples.
	RdpSound(const RdpSound &);
	RdpSound &operator=(const RdpSound &);

	bool Send(const RdpWriter *pMessage);
	bool HandleMessage(void);
	void ReadFormats(RdpReader *pIn);
	bool SendTraining(void);
	void Confirm(uint uBlock);
	bool IsSilent(uint uFrom) const;
	bool SendBlock(void);

	RdpTransport *pTransport;
	uint uChannel;				//0 until Start().
	bool bShow;
	byte Message[SOUND_MESSAGE];
	uint uMessage;				//Bytes of it that have come.
	bool bTooLong;
	bool bFormat;				//The client can play what TediOS has.
	uint uFormat;				//Its number of that.
	bool bReady;
	bool bListening;

	byte *pOut;					//The message with a block.
	short *pBlock;				//The next one.
	uint uInBlock;				//Frames.
	uint uSilence;				//Frames without any sound, at the end of what came until now.
	uint uBlock;				//Its number.
	uint uLengths[SOUND_BLOCKS];	//The frames of each block that was sent.
	uint uFirstBlock;			//The oldest one that it did not confirm.
	uint uQueued;				//The frames of all of these.
	uint uConfirmedAt;			//When the client has said something about them.
	bool bBehind;				//Nothing is sent until it has confirmed most of them.
	uint uPlaysUntil;			//When it has played all of them, by the clock of TediOS.
	uint uRest;					//A part of a millisecond of that, times SOUND_RATE.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
