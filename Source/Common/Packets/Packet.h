////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PACKETS_PACKET_H_
#define _PACKETS_PACKET_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Packet: one message over a PacketConnection. It has a type, which the application decides, an id that a reply copies
        from its request, and data that grows as values are put in it:

            Packet Out(MSG_RENAME);
            Out.PutString("C:\\Old.txt");
            Out.PutString("C:\\New.txt");
            pConnection->Send(&Out);

        and are taken out in the same order. A Get...() past the end, or a string that does not fit, gives 0 or "" and
        sets Failed(), so an application can take out everything and look once:

            char sFrom[MAX_PATH_SIZE];
            In.GetString(sFrom, sizeof(sFrom));
            uint uFlags = In.GetUInt();
            if(In.Failed()) ...

    On the wire every number is little-endian, like on x86 and in .NET, and a string is its length (a uint) and its
        bytes without the 0. See Documentation/Libraries/Packets.md.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PACKET_HEADER_SIZE	12				//uint data size, ushort type, ushort flags, uint id.
#define PACKET_MAX_SIZE		(1024 * 1024)	//The most data that PacketConnection takes by default.

//Types from 0xFF00 on are for the library itself.
#define PACKET_BUSY			0xFF00			//PacketServer has as many clients as it takes: it closes after this.

class Packet {
public:
	Packet(void);
	Packet(ushort uType, uint uId = 0);
	~Packet(void);

	void Reset(ushort uType, uint uId = 0);		//Empty, to write a new one.
	ushort Type(void) { return this->uType; }
	uint Id(void) { return this->uId; }
	void SetId(uint uId) { this->uId = uId; }
	uint Size(void) { return this->uSize; }		//The bytes of data.
	const byte *Data(void) { return this->pBuffer + PACKET_HEADER_SIZE; }

	//Writing. False if there was no memory: then Failed() is true too.
	bool PutByte(byte uValue);
	bool PutBool(bool bValue) { return this->PutByte(bValue ? 1 : 0); }
	bool PutUShort(ushort uValue);
	bool PutUInt(uint uValue);
	bool PutUInt64(ui64 uValue);
	bool PutString(const char *sText);					//NULL is "".
	bool PutBlock(const void *pData, uint uBytes);		//Its size, then the bytes.
	bool PutBytes(const void *pData, uint uBytes);		//Only the bytes: the reader must know how many.
	byte *Reserve(uint uBytes);							//Room for that many bytes at the end, to fill in. NULL if no memory.

	//Reading, from the start of the data.
	byte GetByte(void);
	bool GetBool(void) { return this->GetByte() != 0; }
	ushort GetUShort(void);
	uint GetUInt(void);
	bool GetString(char *sOut, uint uMaxSize);			//Fails if it does not fit, with the 0.
	const byte *GetBlock(uint *uBytes);					//Points into the packet. NULL if it is not all there.
	bool GetBytes(void *pOut, uint uBytes);
	uint Remaining(void) { return this->uSize - this->uRead; }
	void Rewind(void) { this->uRead = 0; this->bFailed = false; }
	bool Failed(void) { return this->bFailed; }

private:
	friend class PacketConnection;

	//Not copied: two packets would free the same buffer.
	Packet(const Packet &);
	Packet &operator=(const Packet &);

	bool Grow(uint uBytes);			//Room for that many more bytes of data.
	bool SetSize(uint uBytes);		//For PacketConnection, which reads the data into it.
	byte *Buffer(void) { return this->pBuffer; }

	byte *pBuffer;		//The header, then the data: sent with one Send().
	uint uCapacity;		//Of the data.
	uint uSize;
	uint uRead;
	ushort uType;
	uint uId;
	bool bFailed;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
