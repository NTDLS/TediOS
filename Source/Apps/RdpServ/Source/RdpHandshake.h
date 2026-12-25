////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPHANDSHAKE_H_
#define _RDPSERV_RDPHANDSHAKE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What both sides tell each other after the encryption, before there is a picture: the size and the colors, the channels, and who logs in.
        The last steps of it are answers of RdpSession, because other messages can come between them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/ServiceLogin/ServicePassword.h"
#include "RdpNames.h"
#include "RdpTransport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RDP_MAX_CHANNELS	31
#define RDP_NAME_SIZE		64
#define RDP_MIN_SIZE		200		//Of the screen, in pixels.
#define RDP_MAX_WIDTH		3840
#define RDP_MAX_HEIGHT		2160

typedef struct _tag_Rdp_Client {
	uint uWidth;			//Of the screen that it wants, within what is possible.
	uint uHeight;
	uint uBits;				//Of a pixel: 32, 24 or 16.
	bool bTellsErrors;		//It can display why the connection ended.
	char sName[RDP_NAME_SIZE];		//Of the other system.
	uint uChannels;			//That it asked for. The first one is RDP_CHANNEL + 1.
	uint uClipboard;		//The channel of the clipboard, 0 if it wants none.
	bool bShowClipboard;	//It wants to see the pieces of a message there, see PIECE_SHOW.
	uint uDynamic;			//The same for the one of RdpWindowSize.
	bool bShowDynamic;
	uint uSound;			//The same for the one of RdpSound. 0 also if the client does not want any.
	bool bShowSound;
	uint uDevices;			//The same for the one of RdpDevices.
	bool bShowDevices;
	RDPTIMEZONE Zone;
	bool bBulk;				//It takes packets of a BulkCompressor.
	uint uUser;				//Its number in T.125.
	bool bPassword;			//It sent one. TediOS has no users, so the name of the user does not matter.
	char sPassword[SERVICE_MAX_PASSWORD + 1];
} RDPCLIENT;

namespace RdpHandshake {
	//Until the client has said who it is. False: the connection is of no use, see the error of the transport or *psError.
	bool Run(RdpTransport *pTransport, RDPCLIENT *pOut, uint uTimeout, const char **psError);

	//What this server can do, which the client answers. The size is the one of the picture.
	bool SendCapabilities(RdpTransport *pTransport, const RDPCLIENT *pClient);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
