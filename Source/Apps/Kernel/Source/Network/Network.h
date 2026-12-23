////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NETWORK_H_
#define _NETWORK_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TCP/IP, over the first network card that is found. The system calls SYS_NET_* lead here.

    The network is divided into "lanes", one for each CPU, see NetStack.h. Every TCP connection belongs to one. Each lane has a thread, which handles
        received frames and the timers of its connections, so that the system answers pings and keeps connections going while processes do
        other things. The card wakes it with an interrupt. A system call that waits for the network waits until a thread handled something for it.

    Nothing in here has the kernel lock. TCP takes the lock of the lane, everything else has gNetworkLock. While a system call waits, it gives
        its lock back, and nothing else does. So everything can change in a wait, also the connection that the caller uses: another
        thread can close it, and it can belong to somebody else then.
    The order of the locks: gNetQuestionLock, gStorageLock, gNetworkLock, the lanes, then the lock of the card. See Locks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"
#include "../../Source/Core/Startup.h"
#include "../Core/Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern MUTEX gNetworkLock;		//The caller has it for GetInfo(), Configure(), Ping(), Resolve() and the ones for UDP. The others take what they need.
extern MUTEX gNetQuestionLock;	//Ping, DNS and DHCP: there is only room for one question of each. Before gNetworkLock.

namespace Network {
	bool Initialize(BootStatusMsg bootStatusMsg);				//Finds the card, and uses System\Network.yaml or DHCP. False if there is no card.
	const char *SettingsError(void);	//What is wrong in System\Network.yaml, "" if nothing.
	void Interrupt(uint uQueue);		//The card has something in this queue. For its interrupt handler.
	void LockAll(void);					//Keeps everything out that can use the memory of a process.
	void UnlockAll(void);
	void DumpStats(void);				//What each lane did, to the serial log.
	void CloseProcess(uint uProcess);	//Closes the connections of a process that exited.

	bool GetInfo(SYSNETINFO *pOut);
	bool Configure(const SYSNETINFO *pIn);
	uint Ping(uint uIp, uint uTimeout, uint uSequence);
	bool Resolve(const char *sName, uint *pIp);

	uint Connect(uint uIp, uint uPort, uint uTimeout, uint uProcess);
	uint Listen(uint uPort, uint uProcess);
	uint Accept(uint uHandle, uint uTimeout, uint uProcess);
	uint Send(uint uHandle, const void *pIn, uint uBytes, uint uProcess);
	uint Receive(uint uHandle, void *pOut, uint uBytes, uint uTimeout, uint uProcess);
	bool Close(uint uHandle, uint uProcess);
	bool GetPeer(uint uHandle, SYSNETPEER *pOut, uint uProcess);

	//UDP, all with gNetworkLock. Its handles start at UDP_HANDLE_BASE, so Close() and GetPeer() know which kind they get.
	uint UdpOpen(uint uPort, uint uProcess);
	uint UdpSend(uint uHandle, uint uIp, uint uPort, const void *pIn, uint uBytes, uint uProcess);
	uint UdpReceive(uint uHandle, void *pOut, uint uBytes, uint uTimeout, SYSNETPEER *pFrom, uint uProcess);
	bool UdpClose(uint uHandle, uint uProcess);
	bool UdpGetPeer(uint uHandle, SYSNETPEER *pOut, uint uProcess);
	void UdpCloseProcess(uint uProcess);
}

#define LISTEN_HANDLE_BASE	0x80000		//Above the handles of connections, see TCP.cpp.
#define UDP_HANDLE_BASE		0x100000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
