///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DESKTOP_CPP_
#define _API_DESKTOP_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Desktop.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Desktop.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Desktop::Create(uint uWidth, uint uHeight, uint uColor)
{
	return SysCall(SYS_DESKTOP_CREATE, uWidth, uHeight, uColor) != 0;
}

bool Desktop::GetInfo(SYSDESKTOPINFO *pOut)
{
	return SysCall(SYS_DESKTOP_GETINFO, (uintptr_t)pOut) != 0;
}

bool Desktop::IsRunning(void)
{
	return SysCall(SYS_DESKTOP_JOIN, false) != 0;
}

bool Desktop::Join(void)
{
	return SysCall(SYS_DESKTOP_JOIN, true) != 0;
}

uint Desktop::List(SYSWINDOWINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_DESKTOP_LIST, (uintptr_t)pOut, uMaxCount);
}

bool Desktop::SetWorkArea(int iX, int iY, uint uWidth, uint uHeight)
{
	return SysCall(SYS_DESKTOP_SETWORKAREA, (uint)iX, (uint)iY, uWidth, uHeight) != 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Desktop::SetSize(uint uWidth, uint uHeight)
{
	return SysCall(SYS_DESKTOP_SETSIZE, uWidth, uHeight) != 0;
}

bool Desktop::PreferencesChanged(void)
{
	return SysCall(SYS_DESKTOP_PREFERENCES) != 0;
}

bool Desktop::WaitEvent(WINDOWEVENT *pOut, uint uTimeout)
{
	return SysCall(SYS_WINDOW_WAITEVENT, (uintptr_t)pOut, uTimeout) != 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Desktop::Activate(uint uWindow)
{
	return SysCall(SYS_WINDOW_ACTIVATE, uWindow) != 0;
}

bool Desktop::SetState(uint uWindow, uint uState)
{
	return SysCall(SYS_WINDOW_SETSTATE, uWindow, uState) != 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
