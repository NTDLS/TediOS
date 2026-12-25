////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _USBINPUT_CPP_
#define _USBINPUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    USB keyboards and mice ("human interface devices"). See the "Device Class Definition for HID" and the "HID Usage Tables" of the USB Implementers Forum.

    Such a device sends reports: a few bytes with all keys and buttons that are down now, and how far it moved. What is where in them is different
        for each, and the device describes it in its report descriptor. ParseReports() makes a list of FIELDs out of that. If it can not, the device is
        asked for the simple reports that were made for the BIOS.

    A report arrives in Reported(), often in an interrupt handler. What changed since the last one goes on to Keyboard.cpp and Mouse.cpp. Keys have numbers
        of their own there, see gKeys, and a USB keyboard does not repeat a key that is held down: Tick() does.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "USB.h"
#include "UsbHost.h"
#include "UsbInput.h"

#include "../Core/MemoryManager.h"
#include "../Desktop/Desktops.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/Mouse.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HID_SET_REPORT		9
#define HID_SET_IDLE		10
#define HID_SET_PROTOCOL	11
#define HID_OUTPUT			0x0200	//The kind of report, with its number.
#define HID_BOOT			1		//USBINTERFACE.uSubClass: it can send simple reports.
#define HID_BOOT_KEYBOARD	1		//USBINTERFACE.uProtocol.
#define HID_BOOT_MOUSE		2

//Pages of usages, which say what a field is.
#define PAGE_DESKTOP		0x01
#define PAGE_KEYS			0x07
#define PAGE_LEDS			0x08
#define PAGE_BUTTONS		0x09
#define USAGE_POINTER		0x01	//Of PAGE_DESKTOP.
#define USAGE_MOUSE			0x02
#define USAGE_KEYBOARD		0x06
#define USAGE_KEYPAD		0x07
#define USAGE_X				0x30
#define USAGE_Y				0x31
#define USAGE_WHEEL			0x38
#define USAGE_LCTRL			0xE0	//Of PAGE_KEYS, the first of 8.
#define KEY_ERRORS			3		//Up to here, usages of PAGE_KEYS are errors, like too many keys at once.

//Items of a report descriptor: the kind, without the size.
#define ITEM_INPUT			0x80
#define ITEM_OUTPUT			0x90
#define ITEM_FEATURE		0xB0
#define ITEM_COLLECTION		0xA0
#define ITEM_END			0xC0
#define ITEM_PAGE			0x04
#define ITEM_MIN			0x14
#define ITEM_MAX			0x24
#define ITEM_SIZE			0x74
#define ITEM_REPORT			0x84
#define ITEM_COUNT			0x94
#define ITEM_PUSH			0xA4
#define ITEM_POP			0xB4
#define ITEM_USAGE			0x08
#define ITEM_USAGE_MIN		0x18
#define ITEM_USAGE_MAX		0x28
#define ITEM_LONG			0xFE

#define FIELD_CONSTANT		1		//The bits of ITEM_INPUT and ITEM_OUTPUT.
#define FIELD_VARIABLE		2		//Else it is a list: which usages are on.
#define FIELD_RELATIVE		4

#define MAX_FIELDS			64
#define MAX_USAGES			32
#define MAX_KEY_REPORTS		4		//Of one device, with keys in them.
#define MAX_ERRORS			10		//In a row, after which the device is given up.
#define REPEAT_DELAY		500		//Milliseconds until a key repeats, and between two of its repeats.
#define REPEAT_TIME			30

typedef struct _tag_Field {
	ushort uPage;
	ushort uUsage;				//The first one.
	ushort uCount;				//How many are next to each other. The usages count up if it is not a list.
	ushort uBit;				//In the report, without its number.
	byte uSize;					//In bits.
	byte uReport;
	bool bList;
	bool bRelative;
	int iMin;
	int iMax;
} FIELD;

//The keys that are down in one kind of report, a bit for each usage.
typedef struct _tag_Key_Report {
	byte uReport;
	bool bUsed;
	uint uDown[8];
} KEYREPORT;

typedef struct _tag_Input {
	USBDEVICE *pDevice;
	byte uInterface;
	USBPIPE Pipe;
	USBTRANSFER Report;
	FIELD Fields[MAX_FIELDS];
	uint uFields;
	bool bNumbers;				//Each report starts with its number.
	bool bKeyboard;
	bool bMouse;
	KEYREPORT Keys[MAX_KEY_REPORTS];
	byte uButtons;

	bool bLeds;
	byte uLedReport;
	uint uLedBytes;				//Of that report.
	int iLedBits[3];			//Where each one is: Num Lock, Caps Lock and Scroll Lock. -1 if there is none.
	uint uLedsSent;

	uint uErrors;
	volatile bool bFailed;		//The last report did not arrive. Work() starts it again.
	struct _tag_Input *pNext;
} INPUT;

//What ParseReports() remembers from item to item.
typedef struct _tag_Item_State {
	ushort uPage;
	int iMin;
	int iMax;
	uint uSize;
	uint uCount;
	byte uReport;
} ITEMSTATE;

typedef struct _tag_Parser {
	ITEMSTATE Now;
	ITEMSTATE Saved[4];
	uint uSaved;
	uint uUsages[MAX_USAGES];	//With the page in the upper half.
	uint uUsageCount;
	uint uUsageMin;
	uint uUsageMax;
	bool bRange;
	uint uDepth;				//Of collections.
	uint uApplication;			//The usage of the outer one.
	uint uInputBits[256];		//How long each report is up to now.
	uint uOutputBits[256];
} PARSER;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The key for each usage of PAGE_KEYS from 0. See "Common/SysCall.H".
static const byte gKeys[] = {
	0, 0, 0, 0,
	KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J, KEY_K, KEY_L, KEY_M,
	KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z,
	2, 3, 4, 5, 6, 7, 8, 9, 10, 11,													//1 to 9, and 0.
	KEY_RETURN, KEY_ESCAPE, KEY_BACKSPACE, KEY_TAB, KEY_SPACE,
	12, 13, 26, 27, 43, 43, 39, 40, 41, 51, 52, 53,									//- = [ ] \ (twice) ; ' ` , . /
	KEY_CAPSLOCK, KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_F11, KEY_F12,
	55 + KEY_EXTENDED, KEY_SCROLLLOCK, KEY_BREAK,										//Print Screen, Scroll Lock and Pause.
	KEY_INSERT, KEY_HOME, KEY_PAGEUP, KEY_DELETE, KEY_END, KEY_PAGEDOWN, KEY_ARROWRIGHT, KEY_ARROWLEFT, KEY_ARROWDOWN, KEY_ARROWUP,
	KEY_NUMLOCK, KEY_NUMPAD_SLASH, 55, KEY_NUMPAD_MINUS, KEY_NUMPAD_PLUS, KEY_RETURN,
	79, 80, 81, 75, KEY_NUMPAD_5, 77, 71, 72, 73, 82, 83,							//The numeric keypad: 1 to 9, 0 and the dot.
	86, 93 + KEY_EXTENDED															//The key next to the left Shift that US keyboards do not have, and the menu key.
};

//The same for the usages from USAGE_LCTRL.
static const byte gModifiers[8] = { KEY_CTRL, KEY_LSHIFT, KEY_ALT, KEY_LWIN, KEY_CTRL + KEY_EXTENDED, KEY_RSHIFT, KEY_ALT + KEY_EXTENDED, KEY_RWIN };

static INPUT *gInputs;						//Only for the USB thread.
static volatile uint gLeds;					//Bits, in the order of INPUT.iLedBits.
static volatile ushort gRepeatKey;			//The key that is held down, 0 if none. These two with gInputLock.
static uint gRepeatAt;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint BitsOf(const byte *pData, uint uBytes, uint uBit, uint uSize)
{
	uint uValue = 0;
	for(uint uIndex = 0; uIndex < uSize && uIndex < 32; uIndex++, uBit++)
	{
		if(uBit / 8 < uBytes && (pData[uBit / 8] & (1u << (uBit % 8))))
		{
			uValue |= 1u << uIndex;
		}
	}
	return uValue;
}

//One value of a field. It is only negative if the field can be.
static int ValueOf(const FIELD *pField, const byte *pData, uint uBytes, uint uIndex)
{
	uint uValue = BitsOf(pData, uBytes, pField->uBit + uIndex * pField->uSize, pField->uSize);
	if(pField->iMin < 0 && pField->uSize < 32 && (uValue & (1u << (pField->uSize - 1))))
	{
		uValue |= ~0u << pField->uSize;
	}
	return (int)uValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ushort KeyOf(uint uUsage)
{
	if(uUsage >= USAGE_LCTRL && uUsage < USAGE_LCTRL + 8)
	{
		return gModifiers[uUsage - USAGE_LCTRL];
	}
	return (uUsage < sizeof(gKeys)) ? gKeys[uUsage] : 0;
}

//With gInputLock.
static void ChangeKey(uint uUsage, bool bDown)
{
	const ushort uKey = KeyOf(uUsage);
	if(!uKey)
	{
		return;
	}
	KBD->HandleKeyChange(uKey, bDown);
	if(!bDown)
	{
		gRepeatKey = (gRepeatKey == uKey) ? 0 : gRepeatKey;
	}
	else if(uUsage < USAGE_LCTRL && uKey != KEY_CAPSLOCK && uKey != KEY_NUMLOCK && uKey != KEY_SCROLLLOCK)
	{
		gRepeatKey = uKey;
		gRepeatAt = GetTickCount() + REPEAT_DELAY;
	}
}

//Tells the keyboard driver what is different between two sets of keys. The releases come first, and Shift comes before the key that is pressed with it.
static void ChangeKeys(const uint *pBefore, const uint *pNow)
{
	if(memcmp((void *)pBefore, (void *)pNow, 32) == 0)
	{
		return;
	}
	const uint uFlags = KLock_Acquire(&gInputLock);
	for(uint uUsage = 0; uUsage < 256; uUsage++)
	{
		const uint uBit = 1u << (uUsage % 32);
		if((pBefore[uUsage / 32] & uBit) && !(pNow[uUsage / 32] & uBit))
		{
			ChangeKey(uUsage, false);
		}
	}
	for(uint uIndex = 0; uIndex < 256; uIndex++)
	{
		const uint uUsage = (uIndex + USAGE_LCTRL) % 256;
		const uint uBit = 1u << (uUsage % 32);
		if(!(pBefore[uUsage / 32] & uBit) && (pNow[uUsage / 32] & uBit))
		{
			ChangeKey(uUsage, true);
		}
	}
	KLock_Release(&gInputLock, uFlags);
	PS2Controller::WakeWaiters();
}

//The keys of all reports together.
static void AllKeys(const INPUT *pInput, uint *pOut)
{
	memset(pOut, 0, 32);
	for(uint uReport = 0; uReport < MAX_KEY_REPORTS; uReport++)
	{
		for(uint uWord = 0; uWord < 8; uWord++)
		{
			pOut[uWord] |= pInput->Keys[uReport].uDown[uWord];
		}
	}
}

static void ReleaseKeys(INPUT *pInput)
{
	uint uBefore[8];
	AllKeys(pInput, uBefore);
	memset(pInput->Keys, 0, sizeof(pInput->Keys));
	uint uNow[8];
	AllKeys(pInput, uNow);
	ChangeKeys(uBefore, uNow);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void HandleKeys(INPUT *pInput, byte uReport, const byte *pData, uint uBytes)
{
	uint uDown[8];
	memset(uDown, 0, sizeof(uDown));
	bool bAny = false;
	for(uint uField = 0; uField < pInput->uFields; uField++)
	{
		const FIELD *pField = &pInput->Fields[uField];
		if(pField->uPage != PAGE_KEYS || pField->uReport != uReport)
		{
			continue;
		}
		bAny = true;
		for(uint uIndex = 0; uIndex < pField->uCount; uIndex++)
		{
			const int iValue = ValueOf(pField, pData, uBytes, uIndex);
			uint uUsage = pField->uUsage + uIndex;
			if(pField->bList)
			{
				if(iValue < pField->iMin || iValue > pField->iMax)
				{
					continue; //No key.
				}
				uUsage = pField->uUsage + (iValue - pField->iMin);
				if(uUsage > 0 && uUsage <= KEY_ERRORS)
				{
					return; //It can not say which keys are down. They stay as they are.
				}
			}
			else if(!iValue)
			{
				continue;
			}
			if(uUsage && uUsage < 256)
			{
				uDown[uUsage / 32] |= 1u << (uUsage % 32);
			}
		}
	}
	if(!bAny)
	{
		return;
	}
	for(uint uIndex = 0; uIndex < MAX_KEY_REPORTS; uIndex++)
	{
		KEYREPORT *pKeys = &pInput->Keys[uIndex];
		if(!pKeys->bUsed || pKeys->uReport == uReport)
		{
			uint uBefore[8];
			uint uNow[8];
			AllKeys(pInput, uBefore);
			pKeys->bUsed = true;
			pKeys->uReport = uReport;
			memcpy(pKeys->uDown, uDown, sizeof(uDown));
			AllKeys(pInput, uNow);
			ChangeKeys(uBefore, uNow);
			return;
		}
	}
}

//From the range of the field to that of Mouse::HandlePosition().
static uint Scale(const FIELD *pField, int iValue)
{
	if(iValue <= pField->iMin || pField->iMax <= pField->iMin)
	{
		return 0;
	}
	if(iValue >= pField->iMax)
	{
		return MOUSE_MAX_POSITION;
	}
	return (uint)((ui64)(uint)(iValue - pField->iMin) * MOUSE_MAX_POSITION / (uint)(pField->iMax - pField->iMin));
}

static void HandleMouse(INPUT *pInput, byte uReport, const byte *pData, uint uBytes)
{
	bool bAny = false;
	bool bButtons = false;
	bool bAbsoluteX = false;
	bool bAbsoluteY = false;
	uint uX = 0;
	uint uY = 0;
	int iX = 0;
	int iY = 0;
	int iWheel = 0;
	byte uButtons = 0;
	for(uint uField = 0; uField < pInput->uFields; uField++)
	{
		const FIELD *pField = &pInput->Fields[uField];
		if(pField->uReport != uReport || pField->uPage == PAGE_KEYS)
		{
			continue;
		}
		bAny = true;
		for(uint uIndex = 0; uIndex < pField->uCount; uIndex++)
		{
			const int iValue = ValueOf(pField, pData, uBytes, uIndex);
			const uint uUsage = pField->uUsage + uIndex;
			if(pField->uPage == PAGE_BUTTONS)
			{
				bButtons = true;
				uButtons |= (iValue && uUsage >= 1 && uUsage <= 3) ? 1u << (uUsage - 1) : 0;
			}
			else if(uUsage == USAGE_WHEEL)
			{
				iWheel -= pField->bRelative ? iValue : 0; //Away from the user is positive here.
			}
			else if(uUsage == USAGE_X && pField->bRelative)
			{
				iX += iValue;
			}
			else if(uUsage == USAGE_Y && pField->bRelative)
			{
				iY += iValue;
			}
			else if(uUsage == USAGE_X)
			{
				bAbsoluteX = true;
				uX = Scale(pField, iValue);
			}
			else if(uUsage == USAGE_Y)
			{
				bAbsoluteY = true;
				uY = Scale(pField, iValue);
			}
		}
	}
	if(!bAny)
	{
		return;
	}
	pInput->uButtons = bButtons ? uButtons : pInput->uButtons;
	if(bAbsoluteX && bAbsoluteY)
	{
		Mouse->HandlePosition(uX, uY, pInput->uButtons, iWheel, true);
	}
	else{
		Mouse->HandleMovement(iX, iY, pInput->uButtons, iWheel);
	}
	PS2Controller::WakeWaiters();
}

//A report arrived, or it failed. With HOST::Lock.
static void Reported(USBTRANSFER *pTransfer)
{
	INPUT *pInput = (INPUT *)pTransfer->pContext;
	if(pTransfer->uStatus == USB_CANCELLED)
	{
		return;
	}
	if(pTransfer->uStatus != USB_DONE)
	{
		pInput->bFailed = true;
		USB::Wake();
		return;
	}
	pInput->uErrors = 0;
	const byte *pData = pTransfer->pData;
	uint uBytes = pTransfer->uMoved;
	if(uBytes > (pInput->bNumbers ? 1u : 0u))
	{
		const byte uReport = pInput->bNumbers ? *pData++ : 0;
		uBytes -= pInput->bNumbers ? 1 : 0;
		if(pInput->bKeyboard)
		{
			HandleKeys(pInput, uReport, pData, uBytes);
		}
		if(pInput->bMouse)
		{
			HandleMouse(pInput, uReport, pData, uBytes);
		}
	}
	(void)UsbSubmitLocked(pTransfer); //For the next one. It fails if the device is gone.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Which usage the value has, with its page.
static uint UsageOf(const PARSER *pParser, uint uIndex)
{
	if(pParser->bRange)
	{
		const uint uUsage = pParser->uUsageMin + uIndex;
		return (uUsage < pParser->uUsageMax) ? uUsage : pParser->uUsageMax;
	}
	if(!pParser->uUsageCount)
	{
		return 0;
	}
	return pParser->uUsages[(uIndex < pParser->uUsageCount) ? uIndex : pParser->uUsageCount - 1];
}

//Is this something that is used here?
static bool IsWanted(uint uApplication, uint uUsage)
{
	const uint uPage = uUsage >> 16;
	const bool bMouse = uApplication == ((PAGE_DESKTOP << 16) | USAGE_MOUSE) || uApplication == ((PAGE_DESKTOP << 16) | USAGE_POINTER);
	const bool bKeyboard = uApplication == ((PAGE_DESKTOP << 16) | USAGE_KEYBOARD) || uApplication == ((PAGE_DESKTOP << 16) | USAGE_KEYPAD);
	const uint uId = uUsage & 0xFFFF;
	return (bKeyboard && uPage == PAGE_KEYS) || (bMouse && uPage == PAGE_BUTTONS)
		|| (bMouse && uPage == PAGE_DESKTOP && (uId == USAGE_X || uId == USAGE_Y || uId == USAGE_WHEEL));
}

static void AddField(INPUT *pInput, const ITEMSTATE *pNow, uint uUsage, uint uCount, uint uBit, uint uKind)
{
	if(pInput->uFields == MAX_FIELDS)
	{
		return;
	}
	FIELD *pField = &pInput->Fields[pInput->uFields++];
	pField->uPage = uUsage >> 16;
	pField->uUsage = uUsage & 0xFFFF;
	pField->uCount = uCount;
	pField->uBit = uBit;
	pField->uSize = pNow->uSize;
	pField->uReport = pNow->uReport;
	pField->bList = !(uKind & FIELD_VARIABLE);
	pField->bRelative = (uKind & FIELD_RELATIVE) != 0;
	pField->iMin = pNow->iMin;
	pField->iMax = pNow->iMax;
	pInput->bKeyboard = pInput->bKeyboard || pField->uPage == PAGE_KEYS;
	pInput->bMouse = pInput->bMouse || pField->uPage != PAGE_KEYS;
}

//The values of one item of the descriptor, which are next to each other in the report.
static void AddInput(INPUT *pInput, PARSER *pParser, uint uKind)
{
	const ITEMSTATE *pNow = &pParser->Now;
	const uint uBit = pParser->uInputBits[pNow->uReport];
	pParser->uInputBits[pNow->uReport] += pNow->uSize * pNow->uCount;
	if((uKind & FIELD_CONSTANT) || !pNow->uSize || pNow->uSize > 32)
	{
		return;
	}
	if(!(uKind & FIELD_VARIABLE))
	{
		if(IsWanted(pParser->uApplication, UsageOf(pParser, 0)))
		{
			AddField(pInput, pNow, UsageOf(pParser, 0), pNow->uCount, uBit, uKind);
		}
		return;
	}
	//Usages in a row become one field.
	uint uIndex = 0;
	while(uIndex < pNow->uCount)
	{
		const uint uFirst = UsageOf(pParser, uIndex);
		uint uCount = 1;
		while(uIndex + uCount < pNow->uCount && UsageOf(pParser, uIndex + uCount) == uFirst + uCount)
		{
			uCount++;
		}
		if(IsWanted(pParser->uApplication, uFirst))
		{
			AddField(pInput, pNow, uFirst, uCount, uBit + uIndex * pNow->uSize, uKind);
		}
		uIndex += uCount;
	}
}

//Only the lights of a keyboard are used.
static void AddOutput(INPUT *pInput, PARSER *pParser, uint uKind)
{
	const ITEMSTATE *pNow = &pParser->Now;
	const uint uBit = pParser->uOutputBits[pNow->uReport];
	pParser->uOutputBits[pNow->uReport] += pNow->uSize * pNow->uCount;
	if((uKind & FIELD_CONSTANT) || !(uKind & FIELD_VARIABLE) || (pInput->bLeds && pInput->uLedReport != pNow->uReport))
	{
		return;
	}
	for(uint uIndex = 0; uIndex < pNow->uCount && uIndex < 256; uIndex++)
	{
		const uint uUsage = UsageOf(pParser, uIndex);
		if((uUsage >> 16) == PAGE_LEDS && (uUsage & 0xFFFF) >= 1 && (uUsage & 0xFFFF) <= 3)
		{
			pInput->bLeds = true;
			pInput->uLedReport = pNow->uReport;
			pInput->iLedBits[(uUsage & 0xFFFF) - 1] = uBit + uIndex * pNow->uSize;
		}
	}
}

//Usages with 1 or 2 bytes are of the current page.
static uint FullUsage(const PARSER *pParser, uint uValue, uint uSize)
{
	return (uSize == 4) ? uValue : ((uint)pParser->Now.uPage << 16) | uValue;
}

//Reads the report descriptor. Returns the bytes of the longest report.
static uint ParseReports(INPUT *pInput, PARSER *pParser, const byte *pItems, uint uBytes)
{
	uint uAt = 0;
	while(uAt < uBytes)
	{
		const byte uPrefix = pItems[uAt++];
		if(uPrefix == ITEM_LONG)
		{
			uAt += (uAt < uBytes) ? pItems[uAt] + 2 : 0; //Nothing uses these.
			continue;
		}
		const uint uSize = ((uPrefix & 3) == 3) ? 4 : (uPrefix & 3);
		if(uAt + uSize > uBytes)
		{
			break;
		}
		uint uValue = 0;
		for(uint uByte = 0; uByte < uSize; uByte++)
		{
			uValue |= (uint)pItems[uAt + uByte] << (uByte * 8);
		}
		const int iValue = (uSize == 1) ? (signed char)uValue : (uSize == 2) ? (short)uValue : (int)uValue;
		uAt += uSize;

		ITEMSTATE *pNow = &pParser->Now;
		bool bMain = false;
		switch(uPrefix & 0xFC)
		{
			case ITEM_PAGE:		pNow->uPage = uValue; break;
			case ITEM_MIN:		pNow->iMin = iValue; break;
			case ITEM_MAX:		pNow->iMax = (iValue < pNow->iMin || (iValue < 0 && pNow->iMin >= 0)) ? (int)uValue : iValue; break; //Many mean a positive number there.
			case ITEM_SIZE:		pNow->uSize = uValue; break;
			case ITEM_COUNT:	pNow->uCount = (uValue < 4096) ? uValue : 0; break;
			case ITEM_REPORT:
				pNow->uReport = uValue;
				pInput->bNumbers = true;
				break;
			case ITEM_PUSH:
				if(pParser->uSaved < 4)
				{
					pParser->Saved[pParser->uSaved++] = *pNow;
				}
				break;
			case ITEM_POP:
				if(pParser->uSaved > 0)
				{
					*pNow = pParser->Saved[--pParser->uSaved];
				}
				break;
			case ITEM_USAGE:
				if(pParser->uUsageCount < MAX_USAGES)
				{
					pParser->uUsages[pParser->uUsageCount++] = FullUsage(pParser, uValue, uSize);
				}
				break;
			case ITEM_USAGE_MIN:
				pParser->uUsageMin = FullUsage(pParser, uValue, uSize);
				break;
			case ITEM_USAGE_MAX:
				pParser->uUsageMax = FullUsage(pParser, uValue, uSize);
				pParser->bRange = true;
				break;
			case ITEM_COLLECTION:
				if(pParser->uDepth++ == 0)
				{
					pParser->uApplication = UsageOf(pParser, 0);
				}
				bMain = true;
				break;
			case ITEM_END:
				pParser->uDepth -= pParser->uDepth ? 1 : 0;
				bMain = true;
				break;
			case ITEM_INPUT:
				AddInput(pInput, pParser, uValue);
				bMain = true;
				break;
			case ITEM_OUTPUT:
				AddOutput(pInput, pParser, uValue);
				bMain = true;
				break;
			case ITEM_FEATURE:
				bMain = true;
				break;
			default:
				break;
		}
		if(bMain)
		{
			pParser->uUsageCount = 0;
			pParser->uUsageMin = 0;
			pParser->uUsageMax = 0;
			pParser->bRange = false;
		}
	}
	uint uLongest = 0;
	for(uint uReport = 0; uReport < 256; uReport++)
	{
		uLongest = (pParser->uInputBits[uReport] > uLongest) ? pParser->uInputBits[uReport] : uLongest;
	}
	pInput->uLedBytes = (pParser->uOutputBits[pInput->uLedReport] + 7) / 8;
	pInput->bLeds = pInput->bLeds && pInput->uLedBytes <= 64;
	return (uLongest + 7) / 8 + (pInput->bNumbers ? 1 : 0);
}

//What a simple report looks like, from the HID specification.
static uint UseSimpleReports(INPUT *pInput, bool bKeyboard)
{
	ITEMSTATE Now;
	memset(&Now, 0, sizeof(Now));
	pInput->uFields = 0;
	pInput->bNumbers = false;
	pInput->bLeds = false;
	Now.uSize = 1;
	Now.iMax = 1;
	if(bKeyboard)
	{
		AddField(pInput, &Now, (PAGE_KEYS << 16) | USAGE_LCTRL, 8, 0, FIELD_VARIABLE);
		Now.uSize = 8;
		Now.iMax = 255;
		AddField(pInput, &Now, PAGE_KEYS << 16, 6, 16, 0);
		pInput->bLeds = true;
		pInput->uLedReport = 0;
		pInput->uLedBytes = 1;
		for(int iLed = 0; iLed < 3; iLed++)
		{
			pInput->iLedBits[iLed] = iLed;
		}
		return 8;
	}
	AddField(pInput, &Now, (PAGE_BUTTONS << 16) | 1, 3, 0, FIELD_VARIABLE);
	Now.uSize = 8;
	Now.iMin = -127;
	Now.iMax = 127;
	AddField(pInput, &Now, (PAGE_DESKTOP << 16) | USAGE_X, 2, 8, FIELD_VARIABLE | FIELD_RELATIVE);
	return 3;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void UsbInput_Detach(void *pContext)
{
	INPUT *pInput = (INPUT *)pContext;
	INPUT **ppLink = &gInputs;
	while(*ppLink && *ppLink != pInput)
	{
		ppLink = &(*ppLink)->pNext;
	}
	if(*ppLink)
	{
		*ppLink = pInput->pNext;
	}
	UsbClose(&pInput->Pipe);
	ReleaseKeys(pInput);
	if(pInput->uButtons)
	{
		Mouse->HandleMovement(0, 0, 0, 0);
		PS2Controller::WakeWaiters();
	}
	UsbFreePages(pInput->Report.pData, 1);
	Serial->Log("USB: a %s is gone.", pInput->bKeyboard ? "keyboard" : "mouse");
	free(pInput);
}

//Finds out what the reports look like. Returns the bytes of the longest one, or 0 if there is nothing to use in them.
static uint PrepareReports(INPUT *pInput, const USBINTERFACE *pInterface)
{
	USBDEVICE *pDevice = pInput->pDevice;
	const bool bBoot = (pInterface->uSubClass == HID_BOOT) && (pInterface->uProtocol == HID_BOOT_KEYBOARD || pInterface->uProtocol == HID_BOOT_MOUSE);
	const uint uWanted = (pInterface->uReportBytes < USB_PAGE) ? pInterface->uReportBytes : USB_PAGE;
	uint uLongest = 0;
	byte *pItems = (byte *)malloc(USB_PAGE);
	PARSER *pParser = (PARSER *)calloc(sizeof(PARSER), 1);
	if(pItems && pParser)
	{
		const int iMoved = uWanted ? UsbControl(pDevice, USB_IN | USB_TO_INTERFACE, USB_GET_DESCRIPTOR, USB_DESC_REPORT << 8, pInput->uInterface, pItems, uWanted) : 0;
		uLongest = (iMoved > 0) ? ParseReports(pInput, pParser, pItems, iMoved) : 0;
	}
	if(pItems)
	{
		free(pItems);
	}
	if(pParser)
	{
		free(pParser);
	}
	const bool bParsed = pInput->uFields > 0 && uLongest <= USB_PAGE;
	if(bBoot)
	{
		(void)UsbControl(pDevice, USB_CLASS_INTERFACE, HID_SET_PROTOCOL, bParsed ? 1 : 0, pInput->uInterface, NULL, 0); //The BIOS may have wanted the simple ones.
	}
	if(!bParsed && bBoot)
	{
		return UseSimpleReports(pInput, pInterface->uProtocol == HID_BOOT_KEYBOARD);
	}
	return bParsed ? uLongest : 0;
}

bool UsbInput_Attach(USBDEVICE *pDevice, const USBINTERFACE *pInterface)
{
	INPUT *pInput = (INPUT *)calloc(sizeof(INPUT), 1);
	if(!pInput)
	{
		return false;
	}
	pInput->pDevice = pDevice;
	pInput->uInterface = pInterface->uNumber;
	pInput->uLedsSent = ~0u;
	for(uint uLed = 0; uLed < 3; uLed++)
	{
		pInput->iLedBits[uLed] = -1;
	}
	const uint uLongest = pInterface->InterruptIn.uMaxPacket ? PrepareReports(pInput, pInterface) : 0;
	if(!uLongest || !(pInput->Report.pData = UsbPages(1)))
	{
		free(pInput);
		return false;
	}
	(void)UsbControl(pDevice, USB_CLASS_INTERFACE, HID_SET_IDLE, 0, pInput->uInterface, NULL, 0); //Only a report when something has changed. Some do not know that.
	if(!UsbOpen(&pInput->Pipe, pDevice, &pInterface->InterruptIn) || !UsbAddFunction(pDevice, UsbInput_Detach, pInput))
	{
		UsbClose(&pInput->Pipe);
		UsbFreePages(pInput->Report.pData, 1);
		free(pInput);
		return false;
	}
	const uint uMaxPacket = pInput->Pipe.uMaxPacket;
	pInput->Report.pPipe = &pInput->Pipe;
	pInput->Report.uBytes = (uLongest + uMaxPacket - 1) / uMaxPacket * uMaxPacket; //Whole packets: a device that sends more than there is room for is an error.
	pInput->Report.uBytes = (pInput->Report.uBytes <= USB_PAGE) ? pInput->Report.uBytes : USB_PAGE;
	pInput->Report.pDone = Reported;
	pInput->Report.pContext = pInput;
	pInput->pNext = gInputs;
	gInputs = pInput;
	Serial->Log("USB: a %s%s, %04x:%04x.", pInput->bKeyboard ? "keyboard" : "mouse", (pInput->bKeyboard && pInput->bMouse) ? " with a mouse" : "",
		(uint)pDevice->uVendor, (uint)pDevice->uProduct);
	if(pInput->bMouse && Mouse->Arrived())
	{
		Desktops::MouseArrived();
	}
	(void)UsbSubmit(&pInput->Report);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void UsbInput::SetLeds(bool bScrollLock, bool bNumLock, bool bCapsLock)
{
	gLeds = (bNumLock ? 1 : 0) | (bCapsLock ? 2 : 0) | (bScrollLock ? 4 : 0);
	USB::Wake();
}

void UsbInput::Tick(void)
{
	if(!gRepeatKey)
	{
		return;
	}
	bool bRepeated = false;
	const uint uFlags = KLock_Acquire(&gInputLock);
	if(gRepeatKey && (int)(GetTickCount() - gRepeatAt) >= 0)
	{
		gRepeatAt = GetTickCount() + REPEAT_TIME;
		KBD->HandleKeyChange(gRepeatKey, true);
		bRepeated = true;
	}
	KLock_Release(&gInputLock, uFlags);
	if(bRepeated)
	{
		PS2Controller::WakeWaiters();
	}
}

static void SendLeds(INPUT *pInput, uint uLeds)
{
	byte Report[65];
	memset(Report, 0, sizeof(Report));
	const uint uStart = pInput->bNumbers ? 1 : 0;
	Report[0] = pInput->bNumbers ? pInput->uLedReport : 0;
	for(uint uLed = 0; uLed < 3; uLed++)
	{
		const int iBit = pInput->iLedBits[uLed];
		if(iBit >= 0 && (uLeds & (1u << uLed)))
		{
			Report[uStart + iBit / 8] |= 1u << (iBit % 8);
		}
	}
	(void)UsbControl(pInput->pDevice, USB_CLASS_INTERFACE, HID_SET_REPORT, HID_OUTPUT | pInput->uLedReport, pInput->uInterface, Report, uStart + pInput->uLedBytes);
}

void UsbInput::Work(void)
{
	for(INPUT *pInput = gInputs; pInput; pInput = pInput->pNext)
	{
		if(pInput->bFailed)
		{
			pInput->bFailed = false;
			if(++pInput->uErrors < MAX_ERRORS)
			{
				(void)UsbClearHalt(&pInput->Pipe);
				(void)UsbSubmit(&pInput->Report);
			}
			else{
				Serial->Log("USB: a %s does not work anymore.", pInput->bKeyboard ? "keyboard" : "mouse");
				ReleaseKeys(pInput);
			}
		}
		const uint uLeds = gLeds;
		if(pInput->bLeds && pInput->uLedsSent != uLeds)
		{
			pInput->uLedsSent = uLeds;
			SendLeds(pInput, uLeds);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
