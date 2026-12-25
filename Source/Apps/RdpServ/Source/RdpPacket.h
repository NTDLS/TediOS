////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPPACKET_H_
#define _RDPSERV_RDPPACKET_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads and writes the messages of RDP. Numbers have their low byte first, except in the outer layers, which come from other standards.
    What a client sends can be anything, so nothing here goes past the end: the rest is zeros then, and Failed() is true.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RdpReader {
public:
	RdpReader(void) { this->Set(NULL, 0); }
	RdpReader(const byte *pIn, uint uBytes) { this->Set(pIn, uBytes); }

	void Set(const byte *pIn, uint uBytes);

	uint Byte(void);
	uint Word(void);
	uint Dword(void);
	ui64 Long(void);						//Eight bytes.
	uint BigWord(void);						//High byte first.
	const byte *Bytes(uint uBytes);			//Where they are, NULL if there are not so many.
	void Skip(uint uBytes) { (void)this->Bytes(uBytes); }
	RdpReader Part(uint uBytes);			//The next ones as something to read. This one goes on after them.

	uint PackedLength(void);				//As in the headers of T.125: one or two bytes.
	uint TagLength(uint uTag);				//The start of a value with a tag (BER), and how many bytes it has. Fails with another tag.

	uint Left(void) const { return this->uEnd - this->uAt; }
	bool Failed(void) const { return this->bFailed; }

private:
	const byte *pIn;
	uint uAt;
	uint uEnd;
	bool bFailed;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Into memory of the caller.
class RdpWriter {
public:
	RdpWriter(byte *pOut, uint uSize);

	void Byte(uint uValue);
	void Word(uint uValue);
	void Dword(uint uValue);
	void Long(ui64 uValue);
	void BigWord(uint uValue);
	void Bytes(const void *pIn, uint uBytes);
	void Zeros(uint uBytes);
	void Skip(uint uBytes);					//They are there already.
	void Text(const char *sText) { this->Bytes(sText, strlen(sText)); }	//Without a null.

	//For lengths that are only known at the end: they are written over what is there.
	void SetWord(uint uAt, uint uValue);
	void SetBigWord(uint uAt, uint uValue);

	const byte *Data(void) const { return this->pOut; }
	uint Length(void) const { return this->uUsed; }
	bool Failed(void) const { return this->bFailed; }

private:
	byte *pOut;
	uint uUsed;
	uint uSize;
	bool bFailed;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
