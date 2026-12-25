////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPNAMES_H_
#define _RDPSERV_RDPNAMES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The names and times of files of Windows, as TediOS has them.

    Names are Unicode there, and code page 437 here. A name with other characters, or a longer one than TediOS can have, gets another one: "R_sum_~3F2A.txt".
        The table remembers which one it is, so that the file can still be used.
    Times are those of the time zone of the client, which it tells at the start.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "RdpPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ZONE_DATE_WORDS		8

typedef struct _tag_Rdp_Time_Zone {
	int iBias;					//Minutes that UTC is later.
	int iStandardBias;			//Added to it, in the time of the year that starts with the date.
	int iDaylightBias;
	ushort Standard[ZONE_DATE_WORDS];	//Year, month, day of the week, which one of the month (5 is the last), hour, minute, second, millisecond.
	ushort Daylight[ZONE_DATE_WORDS];
} RDPTIMEZONE;

namespace RdpTimes {
	void FromWindows(ui64 uTime, const RDPTIMEZONE *pZone, SYSFILETIME *pOut);
	ui64 ToWindows(const SYSFILETIME *pTime, const RDPTIMEZONE *pZone);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RdpNames {
public:
	RdpNames(void);
	~RdpNames(void);

	//The name of a file in a directory of TediOS, which has no "\" at the end but for the root. sOut has FILE_MAX_NAME characters. False if it is none.
	bool FromWindows(const char *sDirectory, const byte *pUnits, uint uUnits, char *sOut);

	//A path of TediOS that starts with "\". Without a null.
	void ToWindows(const char *sPath, RdpWriter *pOut) const;

private:
	RdpNames(const RdpNames &);
	RdpNames &operator=(const RdpNames &);

	typedef struct _tag_Other_Name {
		char *sPath;			//Complete, with the name that TediOS uses.
		byte *pUnits;			//The name of Windows.
		uint uUnits;
	} OTHERNAME;

	const OTHERNAME *Find(const char *sPath, uint uLength) const;
	bool Remember(const char *sPath, const byte *pUnits, uint uUnits);

	OTHERNAME *pOthers;
	uint uOthers;
	uint uRoom;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
