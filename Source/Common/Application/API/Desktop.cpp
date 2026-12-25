///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DESKTOP_CPP_
#define _API_DESKTOP_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Desktop.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Desktop.h"
#include "Clipboard.h"
#include "Heap.h"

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

uint Desktop::List(SYSFORMINFO *pOut, uint uMaxCount)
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

bool Desktop::WaitEvent(FORMEVENT *pOut, uint uTimeout)
{
	return SysCall(SYS_FORM_WAITEVENT, (uintptr_t)pOut, uTimeout) != 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Desktop::Activate(uint uForm)
{
	return SysCall(SYS_FORM_ACTIVATE, uForm) != 0;
}

bool Desktop::SetState(uint uForm, uint uState)
{
	return SysCall(SYS_FORM_SETSTATE, uForm, uState) != 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Desktop::StartDrag(uint uForm, const char *const *sPaths, uint uCount, uint uButton)
{
	uint uBytes;
	char *pData = PackedPaths::Pack(sPaths, uCount, false, &uBytes);
	const bool bStarted = pData && SysCall(SYS_DRAG_START, uForm, (uintptr_t)pData, uBytes, uButton) != 0;
	free(pData);
	return bStarted;
}

char **Desktop::GetDrag(uint uId, uint *pCount)
{
	*pCount = 0;
	const uint uBytes = SysCall(SYS_DRAG_GET, uId, 0, 0);
	char *pData = uBytes ? (char *)malloc(uBytes) : NULL;
	char **sPaths = NULL;
	if(pData && SysCall(SYS_DRAG_GET, uId, (uintptr_t)pData, uBytes) == uBytes)
	{
		sPaths = PackedPaths::Unpack(pData, uBytes, pCount);
	}
	free(pData);
	return sPaths;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
