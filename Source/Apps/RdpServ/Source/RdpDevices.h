////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPDEVICES_H_
#define _RDPSERV_RDPDEVICES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the client shares with this system: the channel "rdpdr" of the document MS-RDPEFS. Its user chooses the drives, before it connects or while it is
        connected. Each becomes a drive of TediOS, see RdpDrive.h. Printers, ports and smart cards are refused.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "RdpChannel.h"
#include "RdpDrive.h"
#include "RdpNames.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEVICES_CHANNEL		"rdpdr"		//Its name.
#define MAX_CLIENT_DRIVES	24

class RdpDevices {
public:
	RdpDevices(RdpTransport *pTransport);
	~RdpDevices(void);

	//When somebody has logged in, not before. sNewClient is the name of the other system. False without memory.
	bool Start(uint uChannel, bool bShow, const char *sNewClient, const RDPTIMEZONE *pNewZone);
	void Stop(void);							//Removes the drives. Everybody who waits for one gets an error.
	void Receive(RdpReader *pIn);
	bool Update(bool bCanCreate);				//False if the client has gone. Without bCanCreate, no new drive gets a letter yet.
	bool IsBusy(void) const;					//An application waits for the client, or did so a moment ago.
	bool HasMore(void) const { return this->Channel.HasMore(); }
	const char *News(void) const;				//Something for the log since the last Update(), or NULL.

private:
	RdpDevices(const RdpDevices &);
	RdpDevices &operator=(const RdpDevices &);

	typedef struct _tag_New_Drive {
		uint uDevice;
		char sName[16];			//Like "C:".
	} NEWDRIVE;

	void SendCapabilities(void);
	void SendNumber(uint uMessage, uint uFirst, uint uSecond);
	void ReadCapabilities(RdpReader *pIn);
	void ReadDevices(RdpReader *pIn);
	void RemoveDevices(RdpReader *pIn);
	void HandleAnswer(RdpReader *pIn);
	void CreateDrive(const NEWDRIVE *pNew);
	void RemoveDrive(uint uDevice);

	RdpChannel Channel;
	const char *sClient;
	const RDPTIMEZONE *pZone;
	RdpDrive *pDrives[MAX_CLIENT_DRIVES];
	uint uDrives;
	NEWDRIVE New[MAX_CLIENT_DRIVES];	//They have no letter yet.
	uint uNew;
	byte *pData;				//DRIVE_MAX_DATA bytes.
	uint uBusyAt;
	bool bWasBusy;
	char sNews[96];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
