////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STARTUP_H_
#define _STARTUP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The messages that are displayed while the kernel starts, such as "Initializing [Memory]: OK".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Source/Drivers/Console.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum BootMsgSeverity {
    BMS_VERBOSE,
    BMS_SUCCESS,
    BMS_FAIL
};

enum BootStepResult {
    BSR_SUCCESS,
    BSR_FAIL,
    BSR_HALT
};

typedef void (*BootStatusMsg)(BootMsgSeverity, const char *statusMessage);

typedef struct _tag_Initialize_Status_Text {
    CONSOLEXY xyEndOfInit;
    uint uScrollCount;  //Console->GetScrollCount() when xyEndOfInit was saved: the line moves up when the screen scrolls.
} INITSTATTEXT, *LPINITSTATTEXT;

void BootStatusMsgCallbak(BootMsgSeverity severity, const char *statusMessage);
void BeginInitText(INITSTATTEXT *pIST, const char *sText);
BootStepResult EndInitText(INITSTATTEXT *pIST, BootStepResult result);

bool VisualSpin(int iCount); //A short "animation".

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
