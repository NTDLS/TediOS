////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_NETWORK_H_
#define _API_NETWORK_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The network as a whole: its address, DHCP, ping and names. Connections are TcpConnection, TcpListener and
        UdpSocket. An IP address is a uint whose bytes are its 4 numbers, see "Common/SysCall.H". Every wait also
        stops when CTRL+C is pressed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IP_TEXT_SIZE	16	//"255.255.255.255" and the 0.

namespace Network {
	bool GetInfo(SYSNETINFO *pOut);			//False if there is no network card.
	//A fixed address, from uIp, uMask, uGateway and uDns. Until TediOS starts again: System\Network.yaml keeps it.
	bool Configure(const SYSNETINFO *pIn);
	bool UseDhcp(void);						//Asks DHCP for an address, waits up to 10 seconds.
	//For a server, which can start before the cable is plugged in: asks DHCP until there is an address, and says so. False if
	//	there is no network card, which it says too, or CTRL+C came.
	bool WaitForAddress(SYSNETINFO *pOut);
	uint Ping(uint uIp, uint uTimeout, uint uSequence); //Milliseconds, or NET_TIMEOUT / NET_ERROR.
	bool Resolve(const char *sName, uint *pIp);	//A name like "example.com", or "10.0.0.1".

	void FormatIp(uint uIp, char *sOut);			//sOut needs IP_TEXT_SIZE characters.
	bool ParseIp(const char *sText, uint *pOut);	//"10.0.0.1".
};


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
