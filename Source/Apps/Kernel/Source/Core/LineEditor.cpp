////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LINEEDITOR_CPP_
#define _LINEEDITOR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Lets the user type and edit a line of text, with the arrow keys, Insert and Delete. Remembers the last lines.
    Ctrl+Z on an empty line is the end of the input, for an application that reads until there is no more.
    Ctrl+V and Shift+Insert type what is in the clipboard. The end of each line in it is like Enter, and what comes after that is typed when the
        application asks for its next line. Ctrl+C throws away what is left.
    Tab is for the application, which can complete what was typed: see LINEINPUT.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "LineEditor.h"
#include "Scheduler.h"
#include "Clipboard.h"

#include "../Drivers/Console.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/PS2Controller.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

LineEditor *Editor = NULL;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Moves the cursor back, also to the previous row. A '\b' would stop at the start of the row.
static void MoveBack(int iCount)
{
    for(; iCount > 0; iCount--)
    {
        Console->MoveCursorBack();
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Draws the text from iPos on, followed by spaces to erase what was there. Returns the cursor to where it was.
static void DrawRest(const char *sText, int iPos, int iLength, int iErase)
{
    for(int iChar = iPos; iChar < iLength; iChar++)
    {
        Console->PutCh(sText[iChar]);
    }
    for(int iChar = 0; iChar < iErase; iChar++)
    {
        Console->PutCh(' ');
    }
    MoveBack(iLength - iPos + iErase);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The text is in the memory of the process, which can change it meanwhile.
static void Remember(char *sOut, const char *sText)
{
    strncpy(sOut, sText, LINE_HISTORY_LENGTH - 1);
    sOut[LINE_HISTORY_LENGTH - 1] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The next key of the paste, if there is one. False at its end.
static bool NextPastedKey(KEYPRESS *pKey)
{
    char cChar;
    if(!Clipboard::NextPasted(Consoles::Current(), &cChar))
    {
        return false;
    }
    memset(pKey, 0, sizeof(KEYPRESS));
    pKey->uKey = (cChar == '\n') ? KEY_RETURN : 0;
    pKey->cCharacter = (cChar == '\n') ? '\0' : cChar;
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A number from the process, which can be anything.
static int Limit(int iValue, int iMax)
{
    return (iValue < 0) ? 0 : (iValue > iMax) ? iMax : iValue;
}

bool LineEditor::GetText(char *sOutBuf, int iMaxSize, LINEINPUT *pLine)
{
    const int iMaxLength = iMaxSize - 1; //Without the terminating null.
    if(iMaxLength < 0)
    {
        return false;
    }
    const LINEINPUT Line = *pLine;
    const bool bTab = (Line.uFlags & LINEINPUT_TAB) != 0;
    const bool bContinue = (Line.uFlags & LINEINPUT_TABBED) != 0; //After a Tab, with the text of the process.

    KEYPRESS KeyPress;

    bool bInsertMode = false;

    int iPos = 0;
    int iLength = 0;
    int iHistoryPos = this->iHistoryCount; //One past the last line is the new, empty one.

    pLine->uFlags = 0;
    pLine->iLength = 0;
    memset(&KeyPress, 0, sizeof(KEYPRESS));

    Console->ShowCursor();
    if(bContinue)
    {
        iLength = Limit(Line.iLength, iMaxLength);
        sOutBuf[iLength] = '\0';
        iHistoryPos -= Limit(Line.iBack, iHistoryPos);
        for(const int iPosition = Limit(Line.iPosition, iLength); iPos < iPosition; iPos++)
        {
            Console->PutCh(sOutBuf[iPos]);
        }
        const int iShown = Limit(Line.iShown, iMaxLength);
        DrawRest(sOutBuf, iPos, iLength, (iShown > iLength) ? iShown - iLength : 0);
        if((bInsertMode = (Line.uFlags & LINEINPUT_INSERT) != 0))
        {
            Console->SetCursorSize(12, 14);
        }
    }
    else{
        memset(sOutBuf, 0, iMaxSize);
        KBD->KillCommand(false); //Only a CTRL+C from now on cancels.
    }

    while(true)
    {
        bool bPasted = false;
        while(!(bPasted = !KBD->KillCommand() && NextPastedKey(&KeyPress)) && !KBD->GetLastKey(&KeyPress))
        {
            if(!PS2Controller::WaitForInput(false, true))
            {
                //Like the command prompt of Windows: display that it was cancelled, and leave the line.
                for(; iPos < iLength; iPos++)
                {
                    Console->MoveCursorForward();
                }
                Console->PutS("^C\n");

                memset(sOutBuf, 0, iMaxSize);
                return false;
            }
        }

        const ushort uKey = KeyPress.uKey;
        if(!bPasted && (((KeyPress.uModifiers & KEYMOD_CTRL) && uKey == KEY_V) || ((KeyPress.uModifiers & KEYMOD_SHIFT) && uKey == KEY_INSERT)))
        {
            Clipboard::Paste(Consoles::Current());
            continue;
        }

        if(!bPasted && (KeyPress.uModifiers & KEYMOD_CTRL) && uKey == KEY_Z)
        {
            if(iLength > 0)
            {
                continue;
            }
            Console->PutS("^Z\n");
            return false; //Without CTRL+C, which is how the application knows the difference.
        }

        if(bTab && !bPasted && uKey == KEY_TAB && !(KeyPress.uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
        {
            MoveBack(iPos);
            pLine->uFlags = LINEINPUT_TAB | LINEINPUT_TABBED | ((KeyPress.uModifiers & KEYMOD_SHIFT) ? LINEINPUT_BACK : 0) | (bInsertMode ? LINEINPUT_INSERT : 0);
            pLine->iLength = iLength;
            pLine->iPosition = iPos;
            pLine->iShown = iLength;
            pLine->iBack = this->iHistoryCount - iHistoryPos;
            return true;
        }

        if(uKey == KEY_ARROWUP || uKey == KEY_ARROWDOWN)
        {
            const int iNewPos = iHistoryPos + (uKey == KEY_ARROWUP ? -1 : 1);
            if(iNewPos < 0 || iNewPos > this->iHistoryCount)
            {
                continue;
            }
            iHistoryPos = iNewPos;

            char sNew[LINE_HISTORY_LENGTH] = "";
            {
                MutexGuard Guard(&this->HistoryLock);
                if(iHistoryPos < this->iHistoryCount)
                {
                    strcpy(sNew, this->sHistory[iHistoryPos]);
                }
            }
            const int iOldLength = iLength;

            MoveBack(iPos);

            //The buffer of the caller can be smaller than the remembered text.
            for(iLength = 0; iLength < iMaxLength && sNew[iLength]; iLength++)
            {
                sOutBuf[iLength] = sNew[iLength];
            }
            sOutBuf[iLength] = '\0';

            Console->PutS(sOutBuf);
            iPos = iLength;
            DrawRest(sOutBuf, iPos, iLength, (iOldLength > iLength) ? iOldLength - iLength : 0);
        }
        else if(uKey == KEY_ARROWLEFT)
        {
            if(iPos > 0)
            {
                MoveBack(1);
                iPos--;
            }
        }
        else if(uKey == KEY_ARROWRIGHT)
        {
            if(iPos < iLength)
            {
                Console->MoveCursorForward();
                iPos++;
            }
        }
        else if(uKey == KEY_INSERT)
        {
            if((bInsertMode = !bInsertMode))
            {
                Console->SetCursorSize(12, 14);
            }
            else{
                Console->ShowCursor();
            }
        }
        else if(uKey == KEY_BACKSPACE || uKey == KEY_DELETE)
        {
            if(uKey == KEY_BACKSPACE)
            {
                if(iPos == 0)
                {
                    continue;
                }
                MoveBack(1); //The rest is the same as Delete.
                iPos--;
            }

            if(iPos < iLength)
            {
                iLength--;
                for(int iChar = iPos; iChar < iLength; iChar++)
                {
                    sOutBuf[iChar] = sOutBuf[iChar + 1];
                }
                sOutBuf[iLength] = '\0';
                DrawRest(sOutBuf, iPos, iLength, 1);
            }
        }
        else if(uKey == KEY_RETURN)
        {
            //Whatever is printed next must not end up in the middle of the line.
            for(; iPos < iLength; iPos++)
            {
                Console->MoveCursorForward();
            }

            sOutBuf[iLength] = '\0';
            if(iLength > 0 && iLength < (int)sizeof(this->sHistory[0])) //Longer text is not remembered.
            {
                MutexGuard Guard(&this->HistoryLock);
                if(this->iHistoryCount < LINE_HISTORY_SIZE )
                {
                    Remember(this->sHistory[this->iHistoryCount++], sOutBuf);
                }
                else{
                    for(int iCache = 0; iCache < this->iHistoryCount - 1; iCache++)
                    {
                        memset(this->sHistory[iCache], 0, sizeof(this->sHistory[iCache]));
                        strcpy(this->sHistory[iCache], this->sHistory[iCache + 1]);
                    }
                    Remember(this->sHistory[this->iHistoryCount - 1], sOutBuf);
                }
            }
            break;
        }
        else if(KeyPress.cCharacter >= ' ') //Not Tab or Esc, they do not take up exactly one place on the screen.
        {
            const bool bInsert = (bInsertMode || bPasted) && iPos < iLength;

            if((bInsert ? iLength : iPos) >= iMaxLength)
            {
                continue; //The line is full.
            }

            if(bInsert)
            {
                //Make room by moving the rest of the line.
                for(int iChar = iLength; iChar > iPos; iChar--)
                {
                    sOutBuf[iChar] = sOutBuf[iChar - 1];
                }
            }
            if(bInsert || iPos == iLength)
            {
                iLength++;
            }

            sOutBuf[iPos++] = KeyPress.cCharacter;
            Console->PutCh(KeyPress.cCharacter);

            if(bInsert)
            {
                DrawRest(sOutBuf, iPos, iLength, 0);
            }
        }
    }

    pLine->iLength = iLength;
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
