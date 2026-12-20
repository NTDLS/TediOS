////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VIDTEST_ENTRY_CPP_
#define _VIDTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests graphics mode:

        VIDTEST                     Displays a test picture, in 1024 x 768 if that is available.
        VIDTEST <width> <height>    The same in another size.
        VIDTEST MODES               Lists the available sizes.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/UI/Canvas.h"
#include "../../../Common/UI/Dialogs.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SPEED_TEST_TIME		2000 //In milliseconds. The timer only ticks 18 times per second, so short times are not accurate.

#define PICTURE_BACKGROUND		RGB(0, 0, 96)
#define PICTURE_TITLE			RGB(0, 128, 128)
#define PICTURE_TEXT			RGB(255, 255, 255)
#define PICTURE_HINT			RGB(255, 255, 0)
#define PICTURE_FRAME			RGB(192, 192, 192)

static Canvas Screen; //Too large for the stack.

//The sizes to try, the first one that is available is used.
static const ushort uPreferredSizes[][2] = { {1024, 768}, {800, 600}, {640, 480} };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int ListModes(void)
{
	GRAPHICSMODE Mode;
	uint uCount = 0;

	printf("\n");
	while(Graphics::GetMode(uCount, &Mode))
	{
		printf("%u x %u, %u bits per pixel\n", Mode.uWidth, Mode.uHeight, Mode.uBitsPerPixel);
		uCount++;
	}
	printf("%u graphics modes\n", uCount);

	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Finds the mode with this size, only to display its details.
static bool FindMode(uint uWidth, uint uHeight, GRAPHICSMODE *pOut)
{
	for(uint uIndex = 0; Graphics::GetMode(uIndex, pOut); uIndex++)
	{
		if(pOut->uWidth == uWidth && pOut->uHeight == uHeight)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void DrawTestPicture(const GRAPHICSMODE *pMode)
{
	const int iWidth = Screen.Width();
	const int iHeight = Screen.Height();
	char sText[128];

	Screen.FillRect(0, 0, iWidth, iHeight, PICTURE_BACKGROUND);

	//A missing line on one of the sides means that the size or the position is wrong.
	Screen.DrawRect(0, 0, iWidth, iHeight, PICTURE_TEXT);

	Screen.FillRect(4, 4, iWidth - 8, 40, PICTURE_TITLE);
	Screen.DrawText(16, 8, "TediOS VidTest", PICTURE_TEXT, 2);
	snprintf(sText, sizeof(sText), "%u x %u, %u bits per pixel", pMode->uWidth, pMode->uHeight, pMode->uBitsPerPixel);
	Screen.DrawText(16, 56, sText, PICTURE_TEXT, 1);

	//Solid colors. The order displays if red and blue are swapped.
	static const struct { const char *sName; uint uColor; } Colors[] = {
		{"Red", RGB(255, 0, 0)}, {"Green", RGB(0, 255, 0)}, {"Blue", RGB(0, 0, 255)}, {"Yellow", RGB(255, 255, 0)},
		{"Cyan", RGB(0, 255, 255)}, {"Magenta", RGB(255, 0, 255)}, {"White", RGB(255, 255, 255)}, {"Black", RGB(0, 0, 0)}
	};
	const int iColors = sizeof(Colors) / sizeof(Colors[0]);
	const int iColorWidth = (iWidth - 32) / iColors;
	for(int iColor = 0; iColor < iColors; iColor++)
	{
		Screen.FillRect(16 + iColor * iColorWidth, 84, iColorWidth, 48, Colors[iColor].uColor);
		Screen.DrawText(16 + iColor * iColorWidth, 136, Colors[iColor].sName, PICTURE_TEXT, 1);
	}

	//Smooth shades of red, green, blue and gray.
	for(int iX = 0; iX < iWidth - 32; iX++)
	{
		const int iShade = (iX * 255) / (iWidth - 33);
		Screen.FillRect(16 + iX, 164, 1, 16, RGB(iShade, 0, 0));
		Screen.FillRect(16 + iX, 180, 1, 16, RGB(0, iShade, 0));
		Screen.FillRect(16 + iX, 196, 1, 16, RGB(0, 0, iShade));
		Screen.FillRect(16 + iX, 212, 1, 16, RGB(iShade, iShade, iShade));
	}

	//Lines and circles in the box on the left, all characters of the font on the right.
	const int iTop = 244;
	const int iBoxHeight = iHeight - iTop - 40;
	const int iBoxWidth = iWidth - (32 * GRAPHICS_FONT_WIDTH) - 64;

	Screen.DrawRect(16, iTop, iBoxWidth, iBoxHeight, PICTURE_FRAME);
	for(int iStep = 0; iStep <= 16; iStep++)
	{
		Screen.DrawLine(16 + (iBoxWidth - 1) * iStep / 16, iTop, 16 + (iBoxWidth - 1) * (16 - iStep) / 16,
			iTop + iBoxHeight - 1, RGB(iStep * 15, 255 - iStep * 15, 255));
	}
	for(int iRadius = 8; iRadius < iBoxHeight / 2; iRadius += 12)
	{
		Screen.DrawCircle(16 + iBoxWidth / 2, iTop + iBoxHeight / 2, iRadius, PICTURE_HINT);
	}

	const int iTextX = iBoxWidth + 40;
	for(int iCharacter = 0; iCharacter < 256; iCharacter++)
	{
		Screen.DrawChar(iTextX + (iCharacter % 32) * GRAPHICS_FONT_WIDTH, iTop + (iCharacter / 32) * (GRAPHICS_FONT_HEIGHT + 2),
			(unsigned char)iCharacter, PICTURE_TEXT, 1);
	}

	Screen.DrawText(16, iHeight - 28, "Draw: mouse, Speed: S, About: A, Exit: Esc", PICTURE_HINT, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static void ShowAbout(const GRAPHICSMODE *pMode)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	Dialogs Box;
	Box.Initialize(&Screen);
	Box.Message(sVerTitle, sVerBlurb);
	DrawTestPicture(pMode);
	Screen.Show();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Measures how often the whole screen can be displayed. The moving box proves that this does not flicker.
static void TestSpeed(const GRAPHICSMODE *pMode)
{
	const int iSize = 64;
	const int iRange = Screen.Width() - iSize;
	const int iY = Screen.Height() / 2;
	char sText[128];

	const uint uStart = GetTickCount();
	uint uMilliSeconds = 0;
	uint uFrames = 0;

	do {
		const int iX = (iRange * uMilliSeconds) / SPEED_TEST_TIME;
		Screen.FillRect(0, iY, Screen.Width(), iSize, RGB(0, 0, 0));
		Screen.FillRect(iX, iY, iSize, iSize, PICTURE_HINT);
		Screen.Show();
		uFrames++;
		uMilliSeconds = GetTickCount() - uStart;
	} while(uMilliSeconds < SPEED_TEST_TIME);

	DrawTestPicture(pMode);
	snprintf(sText, sizeof(sText), "Speed: %u full screens per second", (uFrames * 1000) / uMilliSeconds);
	Screen.DrawText(Screen.Width() - 16 - strlen(sText) * GRAPHICS_FONT_WIDTH, 56, sText, PICTURE_HINT, 1);
	Screen.Show();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Displays what the keyboard or the mouse just did.
static void ShowStatus(const char *sText)
{
	const int iX = Screen.Width() / 2;
	const int iY = Screen.Height() - 28;

	Screen.FillRect(iX, iY, iX - 16, GRAPHICS_FONT_HEIGHT, PICTURE_BACKGROUND);
	Screen.DrawText(iX, iY, sText, PICTURE_HINT, 1);
	Screen.Show(iX, iY, iX - 16, GRAPHICS_FONT_HEIGHT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//All keys and clicks are also in the log, and in text mode after this process exits.
static void ShowKey(const KEYPRESS *pKeyPress)
{
	char sText[128];

	snprintf(sText, sizeof(sText), "Key: %u%s%s%s", pKeyPress->uKey, (pKeyPress->uModifiers & KEYMOD_CTRL) ? " Ctrl" : "",
		(pKeyPress->uModifiers & KEYMOD_ALT) ? " Alt" : "", (pKeyPress->uModifiers & KEYMOD_SHIFT) ? " Shift" : "");
	if(pKeyPress->cCharacter >= ' ')
	{
		snprintf(sText + strlen(sText), sizeof(sText) - strlen(sText), " '%c'", pKeyPress->cCharacter);
	}
	printf("%s\n", sText);
	ShowStatus(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Draws a line to the new position while the left button is down. The wheel changes its color.
static void ShowMouse(const MOUSEEVENT *pEvent)
{
	static const uint uColors[] = { RGB(255, 255, 255), RGB(255, 0, 0), RGB(0, 255, 0), RGB(255, 255, 0) };
	const int iColors = sizeof(uColors) / sizeof(uColors[0]);
	static int iColor = 0;
	static int iLastX = 0;
	static int iLastY = 0;
	char sText[128];

	iColor = (((iColor + pEvent->iWheel) % iColors) + iColors) % iColors;

	if((pEvent->uButtons | pEvent->uChanged) & MOUSEBUTTON_LEFT)
	{
		if(pEvent->uChanged & pEvent->uButtons & MOUSEBUTTON_LEFT)
		{
			iLastX = pEvent->iX; //It was just pressed, so the line starts here.
			iLastY = pEvent->iY;
		}

		const int iLeft = (iLastX < pEvent->iX) ? iLastX : pEvent->iX;
		const int iRight = (iLastX < pEvent->iX) ? pEvent->iX : iLastX;
		const int iTop = (iLastY < pEvent->iY) ? iLastY : pEvent->iY;
		const int iBottom = (iLastY < pEvent->iY) ? pEvent->iY : iLastY;
		Screen.DrawLine(iLastX, iLastY, pEvent->iX, pEvent->iY, uColors[iColor]);
		Screen.Show(iLeft, iTop, iRight - iLeft + 1, iBottom - iTop + 1);

		iLastX = pEvent->iX;
		iLastY = pEvent->iY;
	}

	snprintf(sText, sizeof(sText), "Mouse: %d, %d%s%s%s", pEvent->iX, pEvent->iY, (pEvent->uButtons & MOUSEBUTTON_LEFT) ? " Left" : "",
		(pEvent->uButtons & MOUSEBUTTON_MIDDLE) ? " Middle" : "", (pEvent->uButtons & MOUSEBUTTON_RIGHT) ? " Right" : "");
	if(pEvent->iWheel)
	{
		snprintf(sText + strlen(sText), sizeof(sText) - strlen(sText), " Wheel %d", pEvent->iWheel);
	}
	if(pEvent->uChanged || pEvent->iWheel)
	{
		printf("%s\n", sText);
	}
	ShowStatus(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	uint uWidth = 0;
	uint uHeight = 0;
	GRAPHICSMODE Mode;

	if(strcmpi(sArguments, "MODES") == 0)
	{
		return ListModes();
	}
	else if(*sArguments)
	{
		const char *sHeight = sArguments;
		while(*sHeight && *sHeight != ' ')
		{
			sHeight++;
		}
		uWidth = atoi(sArguments);
		uHeight = atoi(sHeight);
	}
	else{
		for(uint uSize = 0; uSize < sizeof(uPreferredSizes) / sizeof(uPreferredSizes[0]); uSize++)
		{
			if(FindMode(uPreferredSizes[uSize][0], uPreferredSizes[uSize][1], &Mode))
			{
				uWidth = Mode.uWidth;
				uHeight = Mode.uHeight;
				break;
			}
		}
	}

	if(!FindMode(uWidth, uHeight, &Mode))
	{
		printf("\nThis graphics mode is not available. \"VidTest Modes\" lists the ones that are.\n");
		return 1;
	}

	//Draw first, so that the screen is not empty while that happens.
	if(!Screen.Initialize(uWidth, uHeight))
	{
		printf("\nThere is not enough memory.\n");
		return 1;
	}
	DrawTestPicture(&Mode);

	if(!Graphics::Start(uWidth, uHeight))
	{
		printf("\nThe graphics mode could not be started.\n");
		return 1;
	}
	Screen.Show();

	if(!Mouse::ShowPointer())
	{
		ShowStatus("There is no mouse");
	}

	bool bExit = false;
	while(!bExit)
	{
		KEYPRESS KeyPress;
		MOUSEEVENT Event;

		WaitForInput();
		bExit = Keyboard::KillCommand(); //CTRL+C ends it too.
		while(!bExit && Keyboard::TryGetKey(&KeyPress))
		{
			ShowKey(&KeyPress);
			bExit = KeyPress.uKey == KEY_ESCAPE;
			if(KeyPress.uKey == KEY_S)
			{
				TestSpeed(&Mode);
			}
			else if(KeyPress.uKey == KEY_A)
			{
				ShowAbout(&Mode);
			}
		}
		while(Mouse::TryGetEvent(&Event))
		{
			ShowMouse(&Event);
		}
	}

	Graphics::Stop();
	Screen.Destroy();

	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
