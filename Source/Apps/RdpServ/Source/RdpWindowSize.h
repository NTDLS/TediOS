////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPWINDOWSIZE_H_
#define _RDPSERV_RDPWINDOWSIZE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Hears from the client when its window gets another size, so that the desktop can have the same: the document MS-RDPEDISP.

    That comes in a channel inside of another one: "drdynvc" of the document MS-RDPEDYC, in which channels are opened while the connection runs.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RdpTransport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DYNAMIC_CHANNEL		"drdynvc"

class RdpWindowSize {
public:
	RdpWindowSize(RdpTransport *pNewTransport);

	bool Start(uint uNewChannel, bool bNewShow);	//When somebody has logged in, not before. False if the client has gone.
	bool Receive(RdpReader *pIn);					//The same.

	bool HasSize(void) const { return this->uWidth != 0; }	//One that was not taken yet.
	void TakeSize(uint *pWidth, uint *pHeight);

private:
	bool Send(const RdpWriter *pMessage);
	bool OpenChannel(void);
	bool SendLimits(void);
	void ReadLayout(RdpReader *pIn);

	RdpTransport *pTransport;
	uint uChannel;		//0 until Start().
	bool bShow;
	bool bAsked;		//For the channel with the sizes.
	bool bOpen;			//The client has that one.
	uint uWidth;
	uint uHeight;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
