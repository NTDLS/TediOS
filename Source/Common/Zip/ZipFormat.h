////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ZIP_FORMAT_H_
#define _ZIP_FORMAT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    How a zip file looks, after APPNOTE.TXT of PKWARE. Only for the sources in this directory.

    Each file has a local header, its name and its data. After all of them comes the directory: an entry for each with everything
        about it, and where its local header is. The end record is last and says where the directory is, so a zip file is read from
        its end. All numbers have their lowest byte first, like on this processor.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ZIP_LOCAL_SIGNATURE		0x04034B50u
#define ZIP_ENTRY_SIGNATURE		0x02014B50u
#define ZIP_END_SIGNATURE		0x06054B50u

#define ZIP_VERSION				20	//2.0, what is needed for directories and deflate.
#define ZIP_FLAG_ENCRYPTED		0x0001
#define ZIP_METHOD_STORED		0
#define ZIP_METHOD_DEFLATED		8
#define ZIP_ATTRIBUTE_DIRECTORY	0x10	//Of DOS.
#define ZIP_MAX_COMMENT			0xFFFF	//Can be after the end record.
#define ZIP_MAX_ENTRIES			0xFFFE	//0xFFFF and 0xFFFFFFFF mean that the real value is in a Zip64 record.
#define ZIP_IS_ZIP64			0xFFFFFFFFu

#define ZIP_IN_SIZE				32768	//The pieces in which files are read...
#define ZIP_OUT_SIZE			65536	//...and written.

#pragma pack(push, 1)
typedef struct _tag_Zip_Local {
	uint uSignature;
	ushort uVersion;
	ushort uFlags;
	ushort uMethod;
	ushort uTime;
	ushort uDate;
	uint uCrc;				//These three are at ZIP_LOCAL_SIZES.
	uint uPackedSize;
	uint uSize;
	ushort uNameLength;
	ushort uExtraLength;
} ZIPLOCAL;
#define ZIP_LOCAL_SIZES			14

typedef struct _tag_Zip_Directory_Entry {
	uint uSignature;
	ushort uMadeBy;
	ushort uVersion;
	ushort uFlags;
	ushort uMethod;
	ushort uTime;
	ushort uDate;
	uint uCrc;
	uint uPackedSize;
	uint uSize;
	ushort uNameLength;
	ushort uExtraLength;
	ushort uCommentLength;
	ushort uDisk;
	ushort uInternalAttributes;
	uint uAttributes;
	uint uLocalOffset;
} ZIPDIRECTORYENTRY;

typedef struct _tag_Zip_End {
	uint uSignature;
	ushort uDisk;
	ushort uDirectoryDisk;
	ushort uDiskEntries;
	ushort uEntries;
	uint uDirectorySize;
	uint uDirectoryOffset;
	ushort uCommentLength;
} ZIPEND;
#pragma pack(pop)

//Fails to compile if the size is wrong.
typedef char ZIPLOCAL_SIZE_CHECK[sizeof(ZIPLOCAL) == 30 ? 1 : -1];
typedef char ZIPDIRECTORYENTRY_SIZE_CHECK[sizeof(ZIPDIRECTORYENTRY) == 46 ? 1 : -1];
typedef char ZIPEND_SIZE_CHECK[sizeof(ZIPEND) == 22 ? 1 : -1];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Dates are like those of DOS: from 1980, and the seconds are even.
void ZipFromFileTime(const SYSFILETIME *pTime, ushort *pDate, ushort *pClock);
void ZipToFileTime(ushort uDate, ushort uClock, SYSFILETIME *pOut);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
