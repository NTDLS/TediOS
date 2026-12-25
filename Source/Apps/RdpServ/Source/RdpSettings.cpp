////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPSETTINGS_CPP_
#define _RDPSERV_RDPSETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/Text.h"
#include "RdpSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SETTINGS_FILE		"Settings.yaml"
#define CERTIFICATE_FILE	"Certificate.pem"
#define KEY_FILE			"Key.pem"
#define SERVER_NAME			"TediOS"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpSettings::RdpSettings(void)
{
	this->uPort = RDP_DEFAULT_PORT;
	this->uLoginTime = RDP_DEFAULT_LOGIN * 1000;
	this->bStartDesktop = true;
	this->bFollowWindow = true;
	this->bClipboard = true;
	this->bDrives = true;
	this->bSound = true;
	this->bLog = true;
	this->bLogFile = true;
}

bool RdpSettings::Load(void)
{
	char sPath[APPLICATION_MAX_PATH];
	DataDocument Data;
	AppSettings::GetPath(RDP_NAME, SETTINGS_FILE, sPath);
	if(!Data.Load(sPath) && Data.Error() != DATA_ERROR_FILE) //Without the file, everything has its default.
	{
		printf("%s, line %u: %s\n", sPath, Data.ErrorLine(), Data.ErrorText());
		return false;
	}
	const int iPort = Data.GetInt("port", RDP_DEFAULT_PORT);
	const int iLogin = Data.GetInt("loginSeconds", RDP_DEFAULT_LOGIN);
	if(iPort < 1 || iPort > 65535 || iLogin < 5 || iLogin > 3600)
	{
		printf(SETTINGS_FILE ": port is 1 to 65535, and loginSeconds 5 to 3600.\n");
		return false;
	}
	this->uPort = iPort;
	this->uLoginTime = iLogin * 1000;
	this->bStartDesktop = Data.GetBool("startDesktop", true);
	this->bFollowWindow = Data.GetBool("followWindow", true);
	this->bClipboard = Data.GetBool("clipboard", true);
	this->bDrives = Data.GetBool("drives", true);
	this->bSound = Data.GetBool("sound", true);
	this->bLog = Data.GetBool("log", true);
	this->bLogFile = Data.GetBool("logFile", true);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpSettings::LoadCertificate(TlsCertificate *pOut)
{
	char sCertificate[APPLICATION_MAX_PATH];
	char sKey[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	AppSettings::GetPath(RDP_NAME, CERTIFICATE_FILE, sCertificate);
	AppSettings::GetPath(RDP_NAME, KEY_FILE, sKey);
	const bool bCertificate = FileSystem::GetFileInfo(sCertificate, &Info);
	const bool bKey = FileSystem::GetFileInfo(sKey, &Info);
	if(bCertificate || bKey) //Not replaced if only one is there: the other could be a mistake of the user.
	{
		if(!pOut->Load(sCertificate, sKey))
		{
			printf("%s\nDelete " CERTIFICATE_FILE " and " KEY_FILE " in AppData\\" RDP_NAME " to get new ones.\n", pOut->ErrorText());
			return false;
		}
		return true;
	}
	if(!pOut->Make(SERVER_NAME))
	{
		printf("%s\n", pOut->ErrorText());
		return false;
	}
	if(pOut->Save(sCertificate, sKey)) //The directory is there: the password is in it.
	{
		printf("A new certificate was made.\n");
	}
	else{
		FileSystem::DeleteFile(sKey);
		printf("%s\nThe new certificate is only for this time, and clients will warn that it changed.\n", pOut->ErrorText());
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
