////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KEYBOARD_C_
#define _KEYBOARD_C_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Keyboard driver. Translates scan codes to keys and characters. "PS2Controller.cpp" handles the interrupt.
*/

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//--BEGIN NEEDED INCLUDES---

#include "../../../../Common/STDLib.H"

#include "Keyboard.h"
#include "Consoles.h"
#include "PS2Controller.h"

#include "../Core/Loader.H"
#include "../Core/Scheduler.h"
#include "../Core/System.h"
#include "../Desktop/Desktops.h"
#include "../USB/UsbInput.h"

//----END NEEDED INCLUDES---

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Keyboard *KBD = NULL;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//KBDUS means US Keyboard Layout. Scancode table:
static char ucUSA_KB[128][2] = {
	{'\0'     },  // 0
	{27,    27},  // 1 - ESC
	{'1',   '!'},{'2',   '@'},{'3',   '#'},{'4',   '$'},
	{'5',   '%'},{'6',   '^'},{'7',   '&'},{'8',   '*'},
	{'9',   '('},{'0',   ')'},{'-',   '_'},{'=',   '+'},
	{'\b', '\b'}, // 14 - Backspace
	{'\t', '\t'},{'q',   'Q'},{'w',   'W'},{'e',   'E'},
	{'r',   'R'},{'t',   'T'},{'y',   'Y'},{'u',   'U'},
	{'i',   'I'},{'o',   'O'},{'p',   'P'},{'[',   '{'},
	{']',   '}'}, // 27
	{'\r', '\r'}, // 28 - Enter
	{'\0', '\0'}, // 29 - Ctrl
	{'a',   'A'}, // 30
	{'s',   'S'},{'d',   'D'},{'f',   'F'},{'g',   'G'},
	{'h',   'H'},{'j',   'J'},{'k',   'K'},{'l',   'L'},
	{';',   ':'},{'\'',  '"'},{'`',   '~'},
	{'\0', '\0'}, // 42 - Left Shift
	{'\\',  '|'}, // 43
	{'z',   'Z'}, // 44
	{'x',   'X'},{'c',   'C'},{'v',   'V'},{'b',   'B'},
	{'n',   'N'},{'m',   'M'},{',',   '<'},{'.',   '>'},
	{'/',   '?'}, // 53
	{'\0', '\0'}, // 54 - Right Shift
	{'*',   '*'}, // 55 - Numeric keypad '*'
	{'\0', '\0'}, // 56 - Alt
	{' ',	' '}, // 57 - Space bar
	{'\0', '\0'}, // 58 - Caps Lock
	{'\0', '\0'},{'\0', '\0'},{'\0', '\0'},{'\0', '\0'},{'\0', '\0'}, //F1 - F5
	{'\0', '\0'},{'\0', '\0'},{'\0', '\0'},{'\0', '\0'},{'\0', '\0'}, //F6 - F10
	{'\0', '\0'}, // 69 - Num Lock
	{'\0', '\0'}, // 70 - Scroll Lock
	{'7',	'7'}, // 1 - Numeric keypad 7
	{'8',	'8'}, // 2 - Numeric keypad 8
	{'9',	'9'}, // 3 - Numeric keypad 9
	{'-',	'-'}, // 4 - Numeric keypad '-'
	{'4',	'4'}, // 5 - Numeric keypad 4
	{'5',	'5'}, // 6 - Numeric keypad 5
	{'6',	'6'}, // 7 - Numeric keypad 6
	{'+',	'+'}, // 8 - Numeric keypad '+'
	{'1',	'1'}, // 9 - Numeric keypad 1
	{'2',	'2'}, // 0 - Numeric keypad 2
	{'3',	'3'}, // 1 - Numeric keypad 3
	{'0',	'0'}, // 2 - Numeric keypad 0
	{'.',	'.'}, // 3 - Numeric keypad '.'
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::GetNextKey(KEYPRESS *pKeyPress)
{
    while(!this->GetLastKey(pKeyPress))
    {
        if(!PS2Controller::WaitForInput(false, false))
        {
            return false;
        }
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Keyboard::ClearKeys(void)
{
    const uint uFlags = KLock_Acquire(&gInputLock);
    this->iCurrentChars = 0;
    KLock_Release(&gInputLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Keyboard::Pause(const char *sText)
{
	Console->PutS(sText);
	KEYPRESS kp;
	this->GetNextKey(&kp);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Keyboard::Pause(void)
{
	Pause("Press any key to continue...\n");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::GetLastKey(KEYPRESS *pKeyPress)
{
    //Through a copy: the memory of a process must not be used with a KLOCK, it can cause a page fault.
    KEYPRESS Key;
    if(!(Consoles::IsFront() ? this->TakeKey(&Key) : Consoles::TakeHostedKey(Consoles::Current(), &Key)))
    {
        return false;
    }
    memcpy(pKeyPress, &Key, sizeof(KEYPRESS));
    return true;
}

bool Keyboard::CanGetKey(void)
{
    return Consoles::IsFront() ? this->HasKey() : Consoles::Current()->uKeyCount > 0;
}

bool Keyboard::TakeKey(KEYPRESS *pKeyPress)
{
    bool bResult = false;
    const uint uFlags = KLock_Acquire(&gInputLock); //The next key could arrive in the middle of this.
    if(this->iCurrentChars > 0)
    {
        this->iCurrentChars--;
        memcpy(pKeyPress, &this->KeyPress[0], sizeof(KEYPRESS));

        for(int iPos = 0; iPos < (SOFT_BUFFER_SIZE - 1); iPos++)
        {
            memcpy(&this->KeyPress[iPos], &this->KeyPress[iPos+1], sizeof(KEYPRESS));
        }
        bResult = true;
    }
    KLock_Release(&gInputLock, uFlags);

    return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::IsMine(void)
{
    return Consoles::IsFront() || Desktops::FrontProcess() == CurrentProcessId();
}

bool Keyboard::GetState(KEYSTATE *pOut)
{
    if(!this->IsMine())
    {
        memset(pOut, 0, sizeof(KEYSTATE));
        return false;
    }
    KEYSTATE Now;
    const uint uFlags = KLock_Acquire(&gInputLock);
    memcpy(&Now, &this->State, sizeof(KEYSTATE));
    KLock_Release(&gInputLock, uFlags);
    memcpy(pOut, &Now, sizeof(KEYSTATE));
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::UpdateLEDs(void)
{
	UsbInput::SetLeds(this->bScrollLock, this->bNumLock, this->bCapsLock);

	uint uiStatus = 0; //All LEDs off.

	if(this->bScrollLock)
    {
		uiStatus |= 1;
    }
	if(this->bNumLock)
    {
		uiStatus |= 2;
    }
	if(this->bCapsLock)
    {
		uiStatus |= 4;
    }

	// "set LEDs" command. The bottom 3 bits set the LEDs.
	return PS2->SendToKeyboard(K_CMD_LEDS) && PS2->SendToKeyboard(uiStatus);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Most keys send one byte, with SCAN_RELEASED added when the key is released. The keys that the first PC did not have
        send SCAN_EXTENDED before it. For example, the arrow up is SCAN_EXTENDED and then the 8 of the numeric keypad.
    With gInputLock, like everything that it calls.
*/
void Keyboard::HandleScanCode(byte uScanCode)
{
    if(this->uSkip > 0)
    {
        this->uSkip--;
        return;
    }
    if(uScanCode == SCAN_EXTENDED)
    {
        this->bExtended = true;
        return;
    }
    if(uScanCode == SCAN_PAUSE)
    {
        this->uSkip = 2;
        return;
    }

    const bool bExtended = this->bExtended;
    const bool bDown = !(uScanCode & SCAN_RELEASED);
    ushort uKey = uScanCode & ~SCAN_RELEASED;
    this->bExtended = false;

    if(bExtended && (uKey == KEY_LSHIFT || uKey == KEY_RSHIFT))
    {
        return; //Not a real shift. The keyboard simulates it around the arrow keys, for very old software.
    }

    if(bExtended && uKey != KEY_RETURN) //The one on the numeric keypad is the same for us.
    {
        uKey += KEY_EXTENDED;
    }
    this->HandleKeyChange(uKey, bDown);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Keyboard::HandleKeyChange(ushort uKey, bool bDown)
{
    const bool bWasDown = (this->State.uDown[uKey / 32] & (1u << (uKey % 32))) != 0;
    if(bDown)
    {
        this->State.uDown[uKey / 32] |= 1u << (uKey % 32);
    }
    else{
        this->State.uDown[uKey / 32] &= ~(1u << (uKey % 32));
    }

    if(uKey == KEY_LWIN || uKey == KEY_RWIN)
    {
        this->HandleWindowsKey(bDown, bWasDown);
        return;
    }
    if(bDown)
    {
        this->bWindowsAlone = false;
    }
    if(!this->HandleModifier(uKey, bDown) && bDown)
    {
        this->HandleKey(uKey);
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//It counts when it is released: holding it down does not repeat it, and together with another key it does nothing.
void Keyboard::HandleWindowsKey(bool bDown, bool bRepeated)
{
    if(bDown)
    {
        this->bWindowsAlone = this->bWindowsAlone || !bRepeated;
    }
    else if(this->bWindowsAlone)
    {
        this->bWindowsAlone = false;
        this->HandleKey(KEY_LWIN);
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Returns false if this is not Shift, Ctrl or Alt.
bool Keyboard::HandleModifier(ushort uKey, bool bDown)
{
    ushort uModifier = 0;
    bool bRight = false;

    switch(uKey)
    {
        case KEY_LSHIFT:              uModifier = KEYMOD_SHIFT;                break;
        case KEY_RSHIFT:              uModifier = KEYMOD_SHIFT; bRight = true; break;
        case KEY_CTRL:                uModifier = KEYMOD_CTRL;                 break;
        case KEY_CTRL + KEY_EXTENDED: uModifier = KEYMOD_CTRL;  bRight = true; break;
        case KEY_ALT:                 uModifier = KEYMOD_ALT;                  break;
        case KEY_ALT + KEY_EXTENDED:  uModifier = KEYMOD_ALT;   bRight = true; break;
        default:
            return false;
    }

    ushort *pModifiers = bRight ? &this->uRightModifiers : &this->uModifiers;
    if(bDown)
    {
        *pModifiers |= uModifier;
    }
    else{
        *pModifiers &= ~uModifier;
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Returns 0 if the key does not type anything.
uchar Keyboard::GetCharacter(ushort uKey)
{
    const ushort uModifiers = this->uModifiers | this->uRightModifiers;

    if(uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
    {
        return 0;
    }
    if(uKey == KEY_NUMPAD_SLASH)
    {
        return '/';
    }
    if(uKey >= sizeof(ucUSA_KB) / sizeof(ucUSA_KB[0]))
    {
        return 0;
    }

    bool bShift = (uModifiers & KEYMOD_SHIFT) != 0;
    if(this->bCapsLock && ucUSA_KB[uKey][0] >= 'a' && ucUSA_KB[uKey][0] <= 'z')
    {
        bShift = !bShift;
    }
    return ucUSA_KB[uKey][bShift ? 1 : 0];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A key has been pressed, or is being held down.
void Keyboard::HandleKey(ushort uKey)
{
    if(uKey == KEY_CAPSLOCK || uKey == KEY_NUMLOCK || uKey == KEY_SCROLLLOCK)
    {
        if(uKey == KEY_CAPSLOCK)
        {
            this->bCapsLock = !this->bCapsLock;
        }
        else if(uKey == KEY_NUMLOCK)
        {
            this->bNumLock = !this->bNumLock;
        }
        else{
            this->bScrollLock = !this->bScrollLock;
            this->bDump = true; //HandleInterrupt() does it.
        }

        this->UpdateLEDs();
        return;
    }

    const ushort uModifiers = this->uModifiers | this->uRightModifiers;

    if(uKey == KEY_C && (uModifiers & (KEYMOD_CTRL | KEYMOD_ALT | KEYMOD_SHIFT)) == KEYMOD_CTRL)
    {
        Consoles::Break();
        return; //This is not text, so do not store it as a key.
    }
    if((uModifiers & KEYMOD_ALT) && !(uModifiers & KEYMOD_CTRL) && uKey == KEY_F1)
    {
        Consoles::RequestSwitch(0); //Back to the shell. "Switch Id" in the shell displays another process.
        return;
    }

    KEYPRESS NewKey;
    NewKey.cCharacter = this->GetCharacter(uKey);
    NewKey.uKey = uKey;
    NewKey.uModifiers = uModifiers;

    //The numeric keypad has the numbers and the dot, but also the arrows and the keys around them.
    const bool bNumPad = uKey >= KEY_NUMPAD_FIRST && uKey <= KEY_NUMPAD_LAST
        && uKey != KEY_NUMPAD_MINUS && uKey != KEY_NUMPAD_PLUS;
    if(bNumPad && this->bNumLock == ((uModifiers & KEYMOD_SHIFT) != 0))
    {
        NewKey.cCharacter = 0;
        if(uKey != KEY_NUMPAD_5) //There is nothing else on it.
        {
            NewKey.uKey = uKey + KEY_EXTENDED;
        }
    }

    this->StoreKey(&NewKey);
}

void Keyboard::StoreKey(const KEYPRESS *pKeyPress)
{
    if(this->iCurrentChars == SOFT_BUFFER_SIZE)
    {
        //Forget the oldest one.
        for(int iPos = 0; iPos < (SOFT_BUFFER_SIZE - 1); iPos++)
        {
            memcpy(&this->KeyPress[iPos], &this->KeyPress[iPos+1], sizeof(KEYPRESS));
        }
        this->iCurrentChars--;
    }
    memcpy(&this->KeyPress[this->iCurrentChars++], pKeyPress, sizeof(KEYPRESS));
}

void Keyboard::AddKey(const KEYPRESS *pKeyPress)
{
    const uint uFlags = KLock_Acquire(&gInputLock);
    this->StoreKey(pKeyPress);
    KLock_Release(&gInputLock, uFlags);
    PS2Controller::WakeWaiters();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds the key that types this character, and whether it needs Shift. What is really held down, and Caps Lock, do not matter for it.
void Keyboard::HandleCharacter(uchar cCharacter)
{
    const char cWanted = (cCharacter == '\n') ? '\r' : (char)cCharacter;
    for(ushort uKey = 1; uKey < KEY_CAPSLOCK && cWanted; uKey++)
    {
        const bool bShift = ucUSA_KB[uKey][0] != cWanted;
        if(bShift && ucUSA_KB[uKey][1] != cWanted)
        {
            continue;
        }
        const ushort uOldModifiers = this->uModifiers;
        const ushort uOldRightModifiers = this->uRightModifiers;
        const bool bOldCapsLock = this->bCapsLock;
        this->uModifiers = bShift ? KEYMOD_SHIFT : 0;
        this->uRightModifiers = 0;
        this->bCapsLock = false;
        this->HandleKey(uKey);
        this->uModifiers = uOldModifiers;
        this->uRightModifiers = uOldRightModifiers;
        this->bCapsLock = bOldCapsLock;
        return;
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Keyboard::SetLocks(bool bNum, bool bCaps)
{
    if(bNum != this->bNumLock || bCaps != this->bCapsLock)
    {
        this->bNumLock = bNum;
        this->bCapsLock = bCaps;
        this->UpdateLEDs();
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::TakeDump(void)
{
    const bool bResult = this->bDump;
    this->bDump = false;
    return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::KillCommand(void)
{
    return Consoles::Current()->bBreak;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::KillCommand(bool bValue)
{
	VCONSOLE *pConsole = Consoles::Current();
	bool bOldValue = pConsole->bBreak;
    pConsole->bBreak = bValue;
	return bOldValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Called by PS2Controller. Interrupts must be disabled.
bool Keyboard::Initialize(void)
{
    memset(this, 0, sizeof(*this));

    PS2->SendToKeyboard(K_CMD_ENABLE);

    this->bNumLock = true;
    this->UpdateLEDs();

    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
