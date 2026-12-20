////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WINTEST_ENTRY_CPP_
#define _WINTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests the desktops of the kernel with plain windows, without the Forms library. See
        "Documentation/Forms/Design.md".

        WINTEST     Opens two windows. On no desktop, it makes one first.

    Drag a window by its title bar, click inside it to change its color. Keys go to the active window:
        Arrows      Move it.
        Tab         Activates the next window of this application.
        A           Displays the version, or hides it again.
        C           Changes its color.
        M           Minimizes it.
        R           Displays every window of the desktop again (only for the application that made the desktop).
        N           Starts another WINTEST on the same desktop.
        Esc         Closes it. The process exits with its last window, or with CTRL+C.
    Every event is printed, which also puts it in the serial log.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WINDOW_COUNT	2
#define WINDOW_WIDTH	300
#define WINDOW_HEIGHT	200
#define TITLE_HEIGHT	20
#define MOVE_STEP		10

#define COLOR_ACTIVE	0x00204C9Au
#define COLOR_INACTIVE	0x00808080u
#define COLOR_TEXT		0x00FFFFFFu
#define COLOR_BORDER	0x00000000u
#define COLOR_DESKTOP	0x00306080u

static const uint gColors[] = { 0x00F0F0F0u, 0x00F0D0A0u, 0x00B0E0B0u, 0x00B0C8F0u, 0x00F0B0B0u };
#define COLOR_COUNT		(sizeof(gColors) / sizeof(gColors[0]))

typedef struct _tag_Test_Window {
	Window Win;
	uint uColor;			//Index in gColors.
	bool bActive;
	bool bDragging;
	bool bAbout;			//Displays the version.
	int iGrabX;				//Where the title bar was grabbed, in the window.
	int iGrabY;
	char sTitle[32];
} TESTWINDOW;

static byte gFont[GRAPHICS_FONT_BYTES];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Fill(TESTWINDOW *pTest, int iX, int iY, int iWidth, int iHeight, uint uColor)
{
	const int iWindowWidth = pTest->Win.Width();
	for(int iLine = iY; iLine < iY + iHeight; iLine++)
	{
		for(int iColumn = iX; iColumn < iX + iWidth; iColumn++)
		{
			pTest->Win.Pixels()[iLine * iWindowWidth + iColumn] = uColor;
		}
	}
}

static void Text(TESTWINDOW *pTest, int iX, int iY, const char *sText, uint uColor)
{
	const int iWindowWidth = pTest->Win.Width();
	for(; *sText && iX + GRAPHICS_FONT_WIDTH <= iWindowWidth; sText++, iX += GRAPHICS_FONT_WIDTH)
	{
		const byte *pGlyph = &gFont[(byte)*sText * GRAPHICS_FONT_HEIGHT];
		for(int iLine = 0; iLine < GRAPHICS_FONT_HEIGHT; iLine++)
		{
			for(int iBit = 0; iBit < GRAPHICS_FONT_WIDTH; iBit++)
			{
				if(pGlyph[iLine] & (0x80 >> iBit))
				{
					pTest->Win.Pixels()[(iY + iLine) * iWindowWidth + iX + iBit] = uColor;
				}
			}
		}
	}
}

static void Paint(TESTWINDOW *pTest)
{
	const int iWidth = pTest->Win.Width();
	const int iHeight = pTest->Win.Height();
	Fill(pTest, 0, 0, iWidth, iHeight, COLOR_BORDER);
	Fill(pTest, 1, 1, iWidth - 2, TITLE_HEIGHT - 1, pTest->bActive ? COLOR_ACTIVE : COLOR_INACTIVE);
	Fill(pTest, 1, TITLE_HEIGHT, iWidth - 2, iHeight - TITLE_HEIGHT - 1, gColors[pTest->uColor]);
	Text(pTest, 6, 2, pTest->sTitle, COLOR_TEXT);
	Text(pTest, 8, TITLE_HEIGHT + 8, "Drag the title bar.", COLOR_BORDER);
	Text(pTest, 8, TITLE_HEIGHT + 28, "Arrows, Tab, A, C, M, R, N, Esc.", COLOR_BORDER);
	if(pTest->bAbout)
	{
		Text(pTest, 8, TITLE_HEIGHT + 68, TOS_APP_NAME " v" TOS_APP_VERSION " by " TOS_APP_COMPANY, COLOR_BORDER);
		Text(pTest, 8, TITLE_HEIGHT + 108, TOS_APP_DESCRIPTION, COLOR_BORDER);
	}
	pTest->Win.Draw(0, 0, iWidth, iHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The largest mode up to 1024 x 768.
static bool MakeDesktop(void)
{
	GRAPHICSMODE Mode;
	uint uWidth = 0;
	uint uHeight = 0;
	for(uint uIndex = 0; Graphics::GetMode(uIndex, &Mode); uIndex++)
	{
		if(Mode.uWidth <= 1024 && Mode.uHeight <= 768 && Mode.uWidth * Mode.uHeight > uWidth * uHeight)
		{
			uWidth = Mode.uWidth;
			uHeight = Mode.uHeight;
		}
	}
	return uWidth && Desktop::Create(uWidth, uHeight, COLOR_DESKTOP);
}

static TESTWINDOW *Find(TESTWINDOW *pWindows, uint uWindow)
{
	for(int iIndex = 0; iIndex < WINDOW_COUNT; iIndex++)
	{
		if(pWindows[iIndex].Win.IsOpen() && pWindows[iIndex].Win.Handle() == uWindow)
		{
			return &pWindows[iIndex];
		}
	}
	return NULL;
}

static void RestoreAll(void)
{
	SYSWINDOWINFO Info[32];
	const uint uCount = Desktop::List(Info, 32);
	for(uint uIndex = 0; uIndex < uCount && uIndex < 32; uIndex++)
	{
		if(Info[uIndex].uState == WINDOWSTATE_MINIMIZED && !Desktop::SetState(Info[uIndex].uWindow, WINDOWSTATE_NORMAL))
		{
			printf("WinTest %u: window %u can not be restored by this application\n", GetProcessId(), Info[uIndex].uWindow);
		}
	}
}

static void HandleMouse(TESTWINDOW *pTest, const MOUSEEVENT *pMouse)
{
	const bool bPressed = (pMouse->uChanged & pMouse->uButtons & MOUSEBUTTON_LEFT) != 0;
	if(bPressed && pMouse->iY < TITLE_HEIGHT)
	{
		pTest->bDragging = true;
		pTest->iGrabX = pMouse->iX;
		pTest->iGrabY = pMouse->iY;
	}
	else if(bPressed)
	{
		pTest->uColor = (pTest->uColor + 1) % COLOR_COUNT;
		Paint(pTest);
	}
	else if(pTest->bDragging && !(pMouse->uButtons & MOUSEBUTTON_LEFT))
	{
		pTest->bDragging = false;
	}
	else if(pTest->bDragging)
	{
		pTest->Win.SetBounds(pTest->Win.X() + pMouse->iX - pTest->iGrabX, pTest->Win.Y() + pMouse->iY - pTest->iGrabY,
			pTest->Win.Width(), pTest->Win.Height());
	}
}

static void HandleKey(TESTWINDOW *pWindows, TESTWINDOW *pTest, const KEYPRESS *pKey)
{
	Window *pWin = &pTest->Win;
	const char cKey = ToUpper(pKey->cCharacter);
	if(pKey->uKey == KEY_ESCAPE)
	{
		pWin->Destroy();
	}
	else if(pKey->uKey == KEY_ARROWLEFT || pKey->uKey == KEY_ARROWRIGHT || pKey->uKey == KEY_ARROWUP || pKey->uKey == KEY_ARROWDOWN)
	{
		const int iX = pWin->X() + ((pKey->uKey == KEY_ARROWLEFT) ? -MOVE_STEP : (pKey->uKey == KEY_ARROWRIGHT) ? MOVE_STEP : 0);
		const int iY = pWin->Y() + ((pKey->uKey == KEY_ARROWUP) ? -MOVE_STEP : (pKey->uKey == KEY_ARROWDOWN) ? MOVE_STEP : 0);
		pWin->SetBounds(iX, iY, pWin->Width(), pWin->Height());
	}
	else if(pKey->uKey == KEY_TAB)
	{
		for(int iStep = 1; iStep <= WINDOW_COUNT; iStep++)
		{
			TESTWINDOW *pNext = &pWindows[((pTest - pWindows) + iStep) % WINDOW_COUNT];
			if(pNext->Win.IsOpen() && pNext != pTest)
			{
				pNext->Win.Activate();
				break;
			}
		}
	}
	else if(cKey == 'A')
	{
		pTest->bAbout = !pTest->bAbout;
		Paint(pTest);
	}
	else if(cKey == 'C')
	{
		pTest->uColor = (pTest->uColor + 1) % COLOR_COUNT;
		Paint(pTest);
	}
	else if(cKey == 'M')
	{
		pWin->SetState(WINDOWSTATE_MINIMIZED);
	}
	else if(cKey == 'R')
	{
		RestoreAll();
	}
	else if(cKey == 'N')
	{
		uint uId;
		const uint uResult = StartApplication(GetApplicationPath(), "", &uId);
		printf("WinTest %u: started another one: %s %u\n", GetProcessId(), (uResult == PROCESS_EXITED) ? "id" : "failed", uId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const uint uId = GetProcessId();
	SYSDESKTOPINFO Info;
	if(!Desktop::GetInfo(&Info) && (!MakeDesktop() || !Desktop::GetInfo(&Info)))
	{
		printf("There is no graphics mode for a desktop.\n");
		return 1;
	}
	printf("WinTest %u: on the desktop of process %u, %u x %u\n", uId, Info.uOwnerId, Info.uWidth, Info.uHeight);
	Graphics::GetFont(gFont);

	TESTWINDOW Windows[WINDOW_COUNT];
	int iOpen = 0;
	for(int iIndex = 0; iIndex < WINDOW_COUNT; iIndex++)
	{
		TESTWINDOW *pTest = &Windows[iIndex];
		pTest->uColor = (uId + iIndex) % COLOR_COUNT;
		pTest->bActive = false;
		pTest->bDragging = false;
		pTest->bAbout = false;
		snprintf(pTest->sTitle, sizeof(pTest->sTitle), "WinTest %u, window %d", uId, iIndex + 1);
		const int iOffset = ((uId * 40) % 300) + iIndex * 160;
		if(pTest->Win.Create(40 + iOffset, 40 + iOffset / 2, WINDOW_WIDTH, WINDOW_HEIGHT, pTest->sTitle))
		{
			Paint(pTest);
			pTest->Win.SetState(WINDOWSTATE_NORMAL);
			iOpen++;
		}
	}
	if(!iOpen)
	{
		printf("No window could be made.\n");
		return 1;
	}

	Keyboard::KillCommand(false);
	while(iOpen > 0)
	{
		WINDOWEVENT Event;
		if(!Desktop::WaitEvent(&Event))
		{
			if(Keyboard::KillCommand())
			{
				break;
			}
			continue;
		}

		TESTWINDOW *pTest = Find(Windows, Event.uWindow);
		switch(Event.uType)
		{
			case WINDOWEVENT_MOUSE:
				if(Event.Mouse.uChanged)
				{
					printf("WinTest %u: window %u mouse %d,%d buttons %x\n", uId, Event.uWindow, Event.Mouse.iX, Event.Mouse.iY, Event.Mouse.uButtons);
				}
				if(pTest)
				{
					HandleMouse(pTest, &Event.Mouse);
				}
				break;
			case WINDOWEVENT_KEY:
				printf("WinTest %u: window %u key %u '%c'\n", uId, Event.uWindow, Event.Key.uKey, Event.Key.cCharacter ? Event.Key.cCharacter : ' ');
				if(pTest)
				{
					HandleKey(Windows, pTest, &Event.Key);
					iOpen -= pTest->Win.IsOpen() ? 0 : 1;
				}
				break;
			case WINDOWEVENT_ACTIVATED:
			case WINDOWEVENT_DEACTIVATED:
				printf("WinTest %u: window %u %s\n", uId, Event.uWindow, (Event.uType == WINDOWEVENT_ACTIVATED) ? "activated" : "deactivated");
				if(pTest)
				{
					pTest->bActive = (Event.uType == WINDOWEVENT_ACTIVATED);
					Paint(pTest);
				}
				break;
			case WINDOWEVENT_CLOSE:
				return 0;
			case WINDOWEVENT_STATE:
				printf("WinTest %u: window %u state %u\n", uId, Event.uWindow, Event.uData);
				break;
			case WINDOWEVENT_DESKTOP:
				printf("WinTest %u: the desktop changed, window %u\n", uId, Event.uWindow);
				break;
			case WINDOWEVENT_MOUSELEAVE:
				break;
		}
	}

	printf("WinTest %u: exited\n", uId);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
