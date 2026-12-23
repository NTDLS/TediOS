////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BSOD_CPP_
#define _BSOD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Blue Screen of Death, for errors that the kernel can not recover from.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "BSOD.h"
#include "../HyperV/SyntheticVideo.h"
#include "Smp.h"
#include "System.h"

#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/TextScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BSODEx(const char *sFile, const char *sProc, uint ulLine, const char *sText)
{
    StopInterrupts();
	Smp::StopOthers();
	TextScreen::StopDrawing();
	Consoles::Panic(); //Its console comes to the front, in text mode.
	SerialPort::CloseAll(ALL_PROCESSES); //For the log.

	printf("\n");
	Console->SetColor(WHITE, BLUE);
	Console->HideCursor();

	printf(" A critical kernel level error has occurred. The system has been halted.\n");
    Console->DrawHRule();

	printf("\n\tFile: %s\n\tProc: %s\n\tLine: %u -> %s\n",
		sFile, sProc, ulLine, sText);
	SyntheticVideo::ShowAll();

	Hang();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
