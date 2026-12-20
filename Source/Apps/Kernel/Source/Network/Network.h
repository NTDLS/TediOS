////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NETWORK_H_
#define _NETWORK_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TCP/IP, over the first network card that is found. The system calls SYS_NET_* lead here.

    The network thread handles every received frame and the timers of DHCP and TCP, so that the computer answers pings
        and keeps connections going while programs do other things. The card wakes it with an interrupt. A system call
        that waits for the network waits until the thread handled something.

    The kernel only switches threads when one waits, so the system calls and the network thread never run in the network
        code at the same time, and need no lock. They only switch in WaitPoll().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Network {
	bool Initialize(void);				//Finds the card, and uses System\Network.yaml or DHCP. False if there is no card.
	const char *SettingsError(void);	//What is wrong in System\Network.yaml, "" if nothing.
	void CloseProgram(uint uProgram);	//Closes the connections of a program that ended.

	bool GetInfo(SYSNETINFO *pOut);
	bool Configure(const SYSNETINFO *pIn);
	uint Ping(uint uIp, uint uTimeout, uint uSequence);
	bool Resolve(const char *sName, uint *pIp);

	uint Connect(uint uIp, uint uPort, uint uTimeout, uint uProgram);
	uint Listen(uint uPort, uint uProgram);
	uint Accept(uint uHandle, uint uTimeout, uint uProgram);
	uint Send(uint uHandle, const void *pIn, uint uBytes, uint uProgram);
	uint Receive(uint uHandle, void *pOut, uint uBytes, uint uTimeout, uint uProgram);
	bool Close(uint uHandle, uint uProgram);
	bool GetPeer(uint uHandle, SYSNETPEER *pOut, uint uProgram);

	//UDP. Its handles start at UDP_HANDLE_BASE, so Close() and GetPeer() know which kind they get.
	uint UdpOpen(uint uPort, uint uProgram);
	uint UdpSend(uint uHandle, uint uIp, uint uPort, const void *pIn, uint uBytes, uint uProgram);
	uint UdpReceive(uint uHandle, void *pOut, uint uBytes, uint uTimeout, SYSNETPEER *pFrom, uint uProgram);
	bool UdpClose(uint uHandle, uint uProgram);
	bool UdpGetPeer(uint uHandle, SYSNETPEER *pOut, uint uProgram);
	void UdpCloseProgram(uint uProgram);
}

#define UDP_HANDLE_BASE		0x10000		//Above the TCP handles.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
