////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STARTUP_CPP_
#define _STARTUP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The messages that are displayed while the kernel starts, such as "Initializing [Memory]: OK".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Startup.h"
#include "BSOD.h"
#include "System.h"

#include "../Drivers/Console.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BootStatusMsgCallbak(BootMsgSeverity severity, const char *statusMessage)
{
    switch (severity) {
        case BMS_VERBOSE:
            Console->SetColor(LIGHTGRAY, BLACK);
            break;
        case BMS_SUCCESS:
            Console->SetColor(GREEN, BLACK);
            break;
        case BMS_FAIL:
            Console->SetColor(RED, BLACK);
          break;
    }

    printf("%s\n", statusMessage);
    Console->SetColor(WHITE, BLACK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//BeginInitText() and EndInitText() must run on the same console, because the position and the scroll count belong to the one that is
//	current (Console is CurrentTextConsole()). That is so while the kernel starts: only the console of the shell exists, and every step
//	runs on it. Called from a process with a console of its own, the count would come from another console and OK would land on the
//	wrong line.
void BeginInitText(INITSTATTEXT *pIST, const char *sText)
{
    memset(pIST, 0, sizeof(*pIST));
    Console->SetColor(WHITE, BLACK);
    printf("%s: ", sText);
    Console->GetXY(&pIST->xyEndOfInit); //Save the X/Y coords where we will print OK/FAIL/HALT.
    pIST->uScrollCount = Console->GetScrollCount();
    printf("\n");
    Console->SetColor(WHITE, BLACK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BootStepResult EndInitText(INITSTATTEXT *pIST, BootStepResult result)
{
    CONSOLEXY xyReturn;

    Console->GetXY(&xyReturn); //Save the X/Y so we can move back after writing the result.
    //Where we will write OK/FAIL/HALT. If the screen scrolled since then, the line is higher now, or gone if it scrolled off.
    const uint uScrolled = Console->GetScrollCount() - pIST->uScrollCount;
    const bool bVisible = (uScrolled <= pIST->xyEndOfInit.iY);
    if(bVisible)
    {
        Console->GotoXY(pIST->xyEndOfInit.iX, pIST->xyEndOfInit.iY - uScrolled);
    }

    switch(result)
    {
        case BSR_SUCCESS:
            Console->SetColor(GREEN, BLACK);
            if(bVisible)
            {
                printf("OK\n");
            }
            break;
        case BSR_FAIL:
            Console->SetColor(RED, BLACK);
            if(bVisible)
            {
                printf("FAIL\n");
            }
            break;
        case BSR_HALT:
            Console->SetColor(RED, BLACK);
            printf("HALT\n"); //Also when the line is gone: this is where the start ends.
            Hang();
            break;
    }

    //Move the cursor back to where it was before EndInitText().
    Console->GotoXY(xyReturn);
    Console->SetColor(WHITE, BLACK);

    return result;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool VisualSpin(int iCount)
{
    const char sChars[5] = {'/', '-', '\\', '|', '\0'};

    ushort iChar = 0;

    Console->PutCh(' ');

    for(int iDot = 0; iDot < iCount; iDot++)
    {
        if(!sChars[iChar])
        {
            iChar = 0;
        }
        Console->PutCh(sChars[iChar++]);
        Console->PutCh('\b');

        Sleep(55);
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
