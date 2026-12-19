////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ZIP_ZIP_CPP_
#define _ZIP_ZIP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What ZipReader and ZipWriter share.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Zip.h"
#include "ZipFormat.h"
#include "ZlibSetup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *ZipErrorText(uint uError)
{
	switch(uError)
	{
		case ZIP_OK:			return "No error";
		case ZIP_FILE_ERROR:	return "A file could not be read or written";
		case ZIP_NOT_ZIP:		return "It is not a zip file, or it is not complete";
		case ZIP_DAMAGED:		return "It is damaged";
		case ZIP_NOT_SUPPORTED:	return "This kind of zip file is not supported";
		case ZIP_PASSWORD:		return "It has a password, which is not supported";
		case ZIP_BAD_NAME:		return "The name is not valid";
		case ZIP_DUPLICATE:		return "There would be two with the same name";
		case ZIP_TOO_LARGE:		return "It is too large for a zip file";
		case ZIP_NO_MEMORY:		return "There is not enough memory";
		case ZIP_CANCELLED:		return "Cancelled";
	}
	return "Unknown error";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ZipError::ZipError(void)
{
	this->sError = ZipErrorText(ZIP_OK);
}

const char *ZipError::ErrorText(void)
{
	return this->sError;
}

uint ZipError::Fail(uint uError)
{
	this->sError = (uError == ZIP_FILE_ERROR) ? FileSystem::LastErrorText() : ZipErrorText(uError);
	return uError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ZipFromFileTime(const SYSFILETIME *pTime, ushort *pDate, ushort *pClock)
{
	if(pTime->uYear < 1980 || pTime->uYear > 2107)
	{
		*pDate = (1 << 5) | 1; //1 January 1980, the first that there is.
		*pClock = 0;
		return;
	}
	*pDate = (ushort)(((pTime->uYear - 1980) << 9) | (pTime->uMonth << 5) | pTime->uDay);
	*pClock = (ushort)((pTime->uHour << 11) | (pTime->uMinute << 5) | (pTime->uSecond / 2));
}

void ZipToFileTime(ushort uDate, ushort uClock, SYSFILETIME *pOut)
{
	pOut->uYear = (ushort)(1980 + (uDate >> 9));
	pOut->uMonth = (byte)((uDate >> 5) & 15);
	pOut->uDay = (byte)(uDate & 31);
	pOut->uHour = (byte)(uClock >> 11);
	pOut->uMinute = (byte)((uClock >> 5) & 63);
	pOut->uSecond = (byte)((uClock & 31) * 2);
	pOut->uReserved = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

voidpf ZlibAlloc(voidpf pUser, uInt uCount, uInt uSize)
{
	(void)pUser;
	return calloc(uCount, uSize);
}

void ZlibFree(voidpf pUser, voidpf pAddress)
{
	(void)pUser;
	free(pAddress);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
