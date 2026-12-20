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

void BeginInitText(INITSTATTEXT *pIST, const char *sText)
{
    Console->SetColor(WHITE, BLACK);

    printf("Initializing [%s]: ", sText);

    pIST->ibX = 0;
    pIST->ibY = 0;
    pIST->iaX = 0;
    pIST->iaY = 0;

    Console->GetXY(&pIST->ibX, &pIST->ibY); //Save the X/Y coords before we call the passed in Init() proc.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CriticalInitEx(const char *sFile, const char *sProc, uint ulLine, const char *sText, bool bResult)
{
	if(!bResult)
	{
		BSODEx(sFile, sProc, ulLine, sText);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool EndInitText(INITSTATTEXT *pIST, bool bResult)
{
	return EndInitText(pIST, bResult, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool EndInitText(INITSTATTEXT *pIST, bool bResult, bool bCritical)
{
    Console->GetXY(&pIST->iaX, &pIST->iaY); //Save the X/Y coords after we call the passed in Init() proc.

    //If the coords changed, set them back so we can write the OK/FAIL.
    if(pIST->ibX != pIST->iaX || pIST->ibY != pIST->iaY)
    {
        Console->GotoXY(pIST->ibX, pIST->ibY);
    }

    if(bResult)
    {
        Console->SetColor(GREEN, BLACK);
        printf("OK\n");
    }
    else{
        Console->SetColor(RED, BLACK);
        printf("Fail\n");
    }

    //If the coords changed, set them back to where
    //  they were after the call to the passed in Init() proc.
    if(pIST->ibX != pIST->iaX || pIST->ibY != pIST->iaY)
    {
        Console->GotoXY(pIST->iaX, pIST->iaY);
    }

    Console->SetColor(WHITE, BLACK);

	if(bCritical && !bResult)
	{
		Hang();
	}

    return bResult;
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
