////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPSETTINGS_H_
#define _RDPSERV_RDPSETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What RDPSERV keeps in AppData\RdpServ:

        Settings.yaml       The settings. They are read once, at the start. What is not in it has its default.
        Password.yaml       The password as a hash, see ServicePassword.h. The server does not start without it.
        Certificate.pem     By which a client knows this system again. Made at the first start.
        Key.pem             Its secret key.
        Log.txt             Who connected.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/Tls/TlsCertificate.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RDP_NAME				"RdpServ"	//The directory in AppData.
#define RDP_DEFAULT_PORT		3389
#define RDP_DEFAULT_LOGIN		120			//Seconds

class RdpSettings {
public:
	RdpSettings(void);

	bool Load(void);									//False after displaying what is wrong.
	static bool LoadCertificate(TlsCertificate *pOut);	//Or makes it. False after displaying what is wrong.

	uint uPort;
	uint uLoginTime;		//Milliseconds that a client has to log in.
	bool bStartDesktop;		//When somebody logs in and there is none.
	bool bFollowWindow;		//The desktop gets the size of the window of the client.
	bool bClipboard;		//Shared with the client.
	bool bDrives;			//Those of the client are drives here.
	bool bSound;			//The client plays what TediOS plays.
	bool bLog;				//Print who connects.
	bool bLogFile;			//Write that to Log.txt too.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
