////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPSERVER_CPP_
#define _RDPSERV_RDPSERVER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpServer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "RdpServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ACCEPT_WAIT			500		//Milliseconds: how soon sessions that ended are freed.
#define GOODBYE_TIME		500
#define DESKTOP_APPLICATION	"desktop"
#define FALLBACK_FONT		"DejaVu Sans Mono"
#define LARGE_FONT_SIZE		18

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpServer::RdpServer(const RdpSettings *pNewSettings, const TlsCertificate *pNewCertificate)
{
	this->pSettings = pNewSettings;
	this->pCertificate = pNewCertificate;
	this->pFont = NULL;
	this->pLargeFont = NULL;
	memset(this->pSessions, 0, sizeof(this->pSessions));
	memset(&this->ActiveLock, 0, sizeof(this->ActiveLock));
	this->pActive = NULL;
	this->uDesktopId = 0;
	this->pWithDrives = NULL;
	this->bStopping = false;
	this->pLog = new ServiceLog(RDP_NAME, pNewSettings->bLogFile);
	this->pPassword = new ServicePassword(RDP_NAME);
}

RdpServer::~RdpServer(void)
{
	delete this->pPassword;
	delete this->pLog;
}

//The font of the user, or another one if that is the one of the BIOS or is not there.
static const Font *FindFont(const char *sName, int iSize)
{
	const Font *pFont = Font::Get(sName, iSize);
	return pFont ? pFont : Font::Get(FALLBACK_FONT, iSize);
}

bool RdpServer::Start(void)
{
	Theme::Refresh(&this->UserPrefs);
	this->pFont = FindFont(this->UserPrefs.FontName(), this->UserPrefs.FontSize());
	this->pLargeFont = FindFont(this->UserPrefs.FontName(), LARGE_FONT_SIZE);
	if(!this->pFont || !this->pLargeFont)
	{
		printf("There is no font in System\\Fonts.\n");
		return false;
	}
	if(!this->Listener.Listen(this->pSettings->uPort))
	{
		printf("Port %u is in use.\n", this->pSettings->uPort);
		return false;
	}
	return true;
}

void RdpServer::Log(const char *sText)
{
	if(this->pSettings->bLog || this->pSettings->bLogFile)
	{
		this->pLog->Write(sText, this->pSettings->bLog);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//If none is running, and the settings do not say otherwise. It stays when the client is gone.
void RdpServer::StartDesktop(void)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!this->pSettings->bStartDesktop || Desktop::IsRunning()
		|| (this->uDesktopId && WaitProcess(this->uDesktopId, 0, NULL) == PROCESS_RUNNING))
	{
		return;
	}
	const uint uResult = FindApplication(DESKTOP_APPLICATION, sPath) ? StartApplication(sPath, "", &this->uDesktopId) : PROCESS_FILE_ERROR;
	if(uResult != PROCESS_EXITED)
	{
		this->uDesktopId = 0;
		char sText[128];
		snprintf(sText, sizeof(sText), "The desktop %s.", StartErrorText(uResult));
		this->Log(sText);
		return;
	}
	ShowProcess(this->uDesktopId); //It can only become a desktop in front.
}

bool RdpServer::LoggedIn(RdpSession *pSession, uint uWidth, uint uHeight)
{
	MutexGuard Guard(&this->ActiveLock);
	if(!RemoteScreen::Start())
	{
		return false;
	}
	RemoteScreen::SetSize(uWidth, uHeight); //Before there is a desktop, so that it starts with it.
	this->StartDesktop();
	if(this->pActive)
	{
		this->pActive->Replace();
		Sound::StopListening(); //The new one may not want any.
	}
	this->pActive = pSession;
	return true;
}

void RdpServer::SetScreenSize(const RdpSession *pSession, uint uWidth, uint uHeight)
{
	MutexGuard Guard(&this->ActiveLock);
	if(this->pActive == pSession)
	{
		RemoteScreen::SetSize(uWidth, uHeight);
	}
}

void RdpServer::StartSound(const RdpSession *pSession)
{
	MutexGuard Guard(&this->ActiveLock);
	if(this->pActive == pSession)
	{
		(void)Sound::Listen(true);
	}
}

uint RdpServer::ReadSound(const RdpSession *pSession, short *pOut, uint uFrames)
{
	MutexGuard Guard(&this->ActiveLock);
	return (this->pActive == pSession) ? Sound::Read(pOut, uFrames) : 0;
}

bool RdpServer::ReadScreen(const RdpSession *pSession, SYSSCREENSTATE *pOut, uint *pPixels, uint uWidth, uint uHeight, ushort *pText)
{
	MutexGuard Guard(&this->ActiveLock);
	return this->pActive == pSession && RemoteScreen::Read(pOut, pPixels, uWidth, uHeight, pText);
}

bool RdpServer::SendInput(const RdpSession *pSession, const SCREENINPUT *pIn, bool bForce)
{
	MutexGuard Guard(&this->ActiveLock);
	return this->pActive == pSession && RemoteScreen::Send(pIn, bForce);
}

void RdpServer::LoggedOut(RdpSession *pSession)
{
	MutexGuard Guard(&this->ActiveLock);
	if(this->pActive == pSession)
	{
		this->pActive = NULL;
		RemoteScreen::Stop();
		Sound::StopListening();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpServer::TakeDrives(const RdpSession *pSession)
{
	MutexGuard Guard(&this->ActiveLock);
	if(!this->pWithDrives && this->pActive == pSession)
	{
		this->pWithDrives = pSession;
	}
	return this->pWithDrives == pSession;
}

void RdpServer::ReleaseDrives(const RdpSession *pSession)
{
	MutexGuard Guard(&this->ActiveLock);
	this->pWithDrives = (this->pWithDrives == pSession) ? NULL : this->pWithDrives;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpServer::Reap(void)
{
	for(uint uSlot = 0; uSlot < RDP_MAX_CLIENTS; uSlot++)
	{
		RdpSession *pSession = this->pSessions[uSlot];
		int iExitCode;
		if(pSession && !pSession->uFinished && pSession->IsStuck())
		{
			pSession->Transport.Abort();
		}
		if(pSession && pSession->uFinished && WaitThread(pSession->uThread, 1000, &iExitCode) != PROCESS_RUNNING)
		{
			delete pSession;
			this->pSessions[uSlot] = NULL;
		}
	}
}

//The sessions tell their clients that the server stops. Those that do not manage that in time are cut off.
void RdpServer::EndAll(void)
{
	Sleep(GOODBYE_TIME);
	for(uint uSlot = 0; uSlot < RDP_MAX_CLIENTS; uSlot++)
	{
		RdpSession *pSession = this->pSessions[uSlot];
		int iExitCode;
		if(!pSession)
		{
			continue;
		}
		if(!pSession->uFinished)
		{
			pSession->Transport.Abort();
		}
		WaitThread(pSession->uThread, WAIT_FOREVER, &iExitCode);
		delete pSession;
		this->pSessions[uSlot] = NULL;
	}
}

void RdpServer::Run(void)
{
	RdpSession *pNext = NULL;
	Keyboard::KillCommand(false);
	while(!Keyboard::KillCommand())
	{
		this->Reap();
		this->pLog->Flush(false);
		if(!pNext)
		{
			pNext = new RdpSession();
			pNext->pServer = this;
		}
		if(!this->Listener.Accept(&pNext->Transport.Connection, ACCEPT_WAIT))
		{
			continue;
		}

		this->Reap(); //Some can have ended while it waited.
		uint uSlot = 0;
		while(uSlot < RDP_MAX_CLIENTS && this->pSessions[uSlot])
		{
			uSlot++;
		}
		if(uSlot == RDP_MAX_CLIENTS || !CreateThread(&RdpSession::ThreadProc, pNext, &pNext->uThread))
		{
			this->Log("A client was refused, there are too many.");
			pNext->Transport.Connection.Close();
			continue; //It is used for the next one.
		}
		this->pSessions[uSlot] = pNext;
		pNext = NULL;
	}

	//CTRL+C also ends the waits of the sessions. It is cleared before the waits for their threads, or those end at once too.
	this->bStopping = true;
	this->Listener.Close();
	delete pNext;
	Keyboard::KillCommand(false);
	this->EndAll();
	this->pLog->Flush(true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
