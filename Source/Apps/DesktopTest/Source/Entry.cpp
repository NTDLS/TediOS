////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOPTEST_ENTRY_CPP_
#define _DESKTOPTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests the desktops of the kernel with plain forms, without the Forms library. See
        "Documentation/Forms/Design.md".

        DESKTOPTEST     Opens two forms. On no desktop, it makes one first.

    Drag a form by its title bar, click inside it to change its color. Keys go to the active form:
        Arrows      Move it.
        Tab         Activates the next form of this application.
        A           Displays the version, or hides it again.
        C           Changes its color.
        M           Minimizes it.
        R           Displays every form of the desktop again (only for the application that made the desktop).
        N           Starts another DESKTOPTEST on the same desktop.
        Esc         Closes it. The process exits with its last form, or with CTRL+C.
    Every event is printed, which also puts it in the serial log.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORM_COUNT		2
#define FORM_WIDTH		300
#define FORM_HEIGHT		200
#define TITLE_HEIGHT	20
#define MOVE_STEP		10

#define COLOR_ACTIVE	0x00204C9Au
#define COLOR_INACTIVE	0x00808080u
#define COLOR_TEXT		0x00FFFFFFu
#define COLOR_BORDER	0x00000000u
#define COLOR_DESKTOP	0x00306080u

static const uint gColors[] = { 0x00F0F0F0u, 0x00F0D0A0u, 0x00B0E0B0u, 0x00B0C8F0u, 0x00F0B0B0u };
#define COLOR_COUNT		(sizeof(gColors) / sizeof(gColors[0]))

typedef struct _tag_Test_Form {
	FormSurface Surface;
	uint uColor;			//Index in gColors.
	bool bActive;
	bool bDragging;
	bool bAbout;			//Displays the version.
	int iGrabX;				//Where the title bar was grabbed, in the form.
	int iGrabY;
	char sTitle[32];
} TESTFORM;

static byte gFont[GRAPHICS_FONT_BYTES];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Fill(TESTFORM *pTest, int iX, int iY, int iWidth, int iHeight, uint uColor)
{
	const int iFormWidth = pTest->Surface.Width();
	for(int iLine = iY; iLine < iY + iHeight; iLine++)
	{
		for(int iColumn = iX; iColumn < iX + iWidth; iColumn++)
		{
			pTest->Surface.Pixels()[iLine * iFormWidth + iColumn] = uColor;
		}
	}
}

static void Text(TESTFORM *pTest, int iX, int iY, const char *sText, uint uColor)
{
	const int iFormWidth = pTest->Surface.Width();
	for(; *sText && iX + GRAPHICS_FONT_WIDTH <= iFormWidth; sText++, iX += GRAPHICS_FONT_WIDTH)
	{
		const byte *pGlyph = &gFont[(byte)*sText * GRAPHICS_FONT_HEIGHT];
		for(int iLine = 0; iLine < GRAPHICS_FONT_HEIGHT; iLine++)
		{
			for(int iBit = 0; iBit < GRAPHICS_FONT_WIDTH; iBit++)
			{
				if(pGlyph[iLine] & (0x80 >> iBit))
				{
					pTest->Surface.Pixels()[(iY + iLine) * iFormWidth + iX + iBit] = uColor;
				}
			}
		}
	}
}

static void Paint(TESTFORM *pTest)
{
	const int iWidth = pTest->Surface.Width();
	const int iHeight = pTest->Surface.Height();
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
	pTest->Surface.Draw(0, 0, iWidth, iHeight);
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

static TESTFORM *Find(TESTFORM *pForms, uint uForm)
{
	for(int iIndex = 0; iIndex < FORM_COUNT; iIndex++)
	{
		if(pForms[iIndex].Surface.IsOpen() && pForms[iIndex].Surface.Handle() == uForm)
		{
			return &pForms[iIndex];
		}
	}
	return NULL;
}

static void RestoreAll(void)
{
	SYSFORMINFO Info[32];
	const uint uCount = Desktop::List(Info, 32);
	for(uint uIndex = 0; uIndex < uCount && uIndex < 32; uIndex++)
	{
		if(Info[uIndex].uState == FORMSTATE_MINIMIZED && !Desktop::SetState(Info[uIndex].uForm, FORMSTATE_NORMAL))
		{
			printf("DesktopTest %u: form %u can not be restored by this application\n", GetProcessId(), Info[uIndex].uForm);
		}
	}
}

static void HandleMouse(TESTFORM *pTest, const MOUSEEVENT *pMouse)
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
		pTest->Surface.SetBounds(pTest->Surface.X() + pMouse->iX - pTest->iGrabX, pTest->Surface.Y() + pMouse->iY - pTest->iGrabY,
			pTest->Surface.Width(), pTest->Surface.Height());
	}
}

static void HandleKey(TESTFORM *pForms, TESTFORM *pTest, const KEYPRESS *pKey)
{
	FormSurface *pSurface = &pTest->Surface;
	const char cKey = ToUpper(pKey->cCharacter);
	if(pKey->uKey == KEY_ESCAPE)
	{
		pSurface->Destroy();
	}
	else if(pKey->uKey == KEY_ARROWLEFT || pKey->uKey == KEY_ARROWRIGHT || pKey->uKey == KEY_ARROWUP || pKey->uKey == KEY_ARROWDOWN)
	{
		const int iX = pSurface->X() + ((pKey->uKey == KEY_ARROWLEFT) ? -MOVE_STEP : (pKey->uKey == KEY_ARROWRIGHT) ? MOVE_STEP : 0);
		const int iY = pSurface->Y() + ((pKey->uKey == KEY_ARROWUP) ? -MOVE_STEP : (pKey->uKey == KEY_ARROWDOWN) ? MOVE_STEP : 0);
		pSurface->SetBounds(iX, iY, pSurface->Width(), pSurface->Height());
	}
	else if(pKey->uKey == KEY_TAB)
	{
		for(int iStep = 1; iStep <= FORM_COUNT; iStep++)
		{
			TESTFORM *pNext = &pForms[((pTest - pForms) + iStep) % FORM_COUNT];
			if(pNext->Surface.IsOpen() && pNext != pTest)
			{
				pNext->Surface.Activate();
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
		pSurface->SetState(FORMSTATE_MINIMIZED);
	}
	else if(cKey == 'R')
	{
		RestoreAll();
	}
	else if(cKey == 'N')
	{
		uint uId;
		const uint uResult = StartApplication(GetApplicationPath(), "", &uId);
		printf("DesktopTest %u: started another one: %s %u\n", GetProcessId(), (uResult == PROCESS_EXITED) ? "id" : "failed", uId);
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
	printf("DesktopTest %u: on the desktop of process %u, %u x %u\n", uId, Info.uOwnerId, Info.uWidth, Info.uHeight);
	Graphics::GetFont(gFont);

	TESTFORM Windows[FORM_COUNT];
	int iOpen = 0;
	for(int iIndex = 0; iIndex < FORM_COUNT; iIndex++)
	{
		TESTFORM *pTest = &Windows[iIndex];
		pTest->uColor = (uId + iIndex) % COLOR_COUNT;
		pTest->bActive = false;
		pTest->bDragging = false;
		pTest->bAbout = false;
		snprintf(pTest->sTitle, sizeof(pTest->sTitle), "DesktopTest %u, form %d", uId, iIndex + 1);
		const int iOffset = ((uId * 40) % 300) + iIndex * 160;
		if(pTest->Surface.Create(40 + iOffset, 40 + iOffset / 2, FORM_WIDTH, FORM_HEIGHT, pTest->sTitle))
		{
			Paint(pTest);
			pTest->Surface.SetState(FORMSTATE_NORMAL);
			iOpen++;
		}
	}
	if(!iOpen)
	{
		printf("No form could be made.\n");
		return 1;
	}

	Keyboard::KillCommand(false);
	while(iOpen > 0)
	{
		FORMEVENT Event;
		if(!Desktop::WaitEvent(&Event))
		{
			if(Keyboard::KillCommand())
			{
				break;
			}
			continue;
		}

		TESTFORM *pTest = Find(Windows, Event.uForm);
		switch(Event.uType)
		{
			case FORMEVENT_MOUSE:
				if(Event.Mouse.uChanged)
				{
					printf("DesktopTest %u: form %u mouse %d,%d buttons %x\n", uId, Event.uForm, Event.Mouse.iX, Event.Mouse.iY, Event.Mouse.uButtons);
				}
				if(pTest)
				{
					HandleMouse(pTest, &Event.Mouse);
				}
				break;
			case FORMEVENT_KEY:
				printf("DesktopTest %u: form %u key %u '%c'\n", uId, Event.uForm, Event.Key.uKey, Event.Key.cCharacter ? Event.Key.cCharacter : ' ');
				if(pTest)
				{
					HandleKey(Windows, pTest, &Event.Key);
					iOpen -= pTest->Surface.IsOpen() ? 0 : 1;
				}
				break;
			case FORMEVENT_ACTIVATED:
			case FORMEVENT_DEACTIVATED:
				printf("DesktopTest %u: form %u %s\n", uId, Event.uForm, (Event.uType == FORMEVENT_ACTIVATED) ? "activated" : "deactivated");
				if(pTest)
				{
					pTest->bActive = (Event.uType == FORMEVENT_ACTIVATED);
					Paint(pTest);
				}
				break;
			case FORMEVENT_CLOSE:
				return 0;
			case FORMEVENT_STATE:
				printf("DesktopTest %u: form %u state %u\n", uId, Event.uForm, Event.uData);
				break;
			case FORMEVENT_DESKTOP:
				printf("DesktopTest %u: the desktop changed, form %u\n", uId, Event.uForm);
				break;
			case FORMEVENT_MOUSELEAVE:
				break;
		}
	}

	printf("DesktopTest %u: exited\n", uId);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
