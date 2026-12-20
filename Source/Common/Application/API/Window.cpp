///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_WINDOW_CPP_
#define _API_WINDOW_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Window.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "Window.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Window::Window(void)
{
	this->uHandle = 0;
	this->pPixels = NULL;
	this->iX = 0;
	this->iY = 0;
	this->uWidth = 0;
	this->uHeight = 0;
}

Window::~Window(void)
{
	this->Destroy();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Window::Create(int iX, int iY, uint uWidth, uint uHeight, const char *sTitle, uint uFlags)
{
	this->Destroy();

	WINDOWCREATE Create;
	memset(&Create, 0, sizeof(Create));
	Create.iX = iX;
	Create.iY = iY;
	Create.uWidth = uWidth;
	Create.uHeight = uHeight;
	Create.uFlags = uFlags;
	for(uint uChar = 0; sTitle && sTitle[uChar] && uChar < WINDOW_TITLE_SIZE - 1; uChar++)
	{
		Create.sTitle[uChar] = sTitle[uChar];
	}

	this->uHandle = SysCall(SYS_WINDOW_CREATE, (uintptr_t)&Create);
	if(this->uHandle)
	{
		this->pPixels = (uint *)SysCall(SYS_WINDOW_GETPIXELS, this->uHandle);
		this->iX = iX;
		this->iY = iY;
		this->uWidth = uWidth;
		this->uHeight = uHeight;
	}
	return this->uHandle != 0;
}

void Window::Destroy(void)
{
	if(this->uHandle)
	{
		SysCall(SYS_WINDOW_DESTROY, this->uHandle);
		this->uHandle = 0;
		this->pPixels = NULL;
	}
}

bool Window::IsOpen(void)
{
	return this->uHandle != 0;
}

uint Window::Handle(void)
{
	return this->uHandle;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Window::SetBounds(int iX, int iY, uint uWidth, uint uHeight)
{
	if(!this->uHandle || !SysCall(SYS_WINDOW_SETBOUNDS, this->uHandle, (uint)iX, (uint)iY, uWidth, uHeight))
	{
		return false;
	}
	if(uWidth != this->uWidth || uHeight != this->uHeight)
	{
		this->pPixels = (uint *)SysCall(SYS_WINDOW_GETPIXELS, this->uHandle);
	}
	this->iX = iX;
	this->iY = iY;
	this->uWidth = uWidth;
	this->uHeight = uHeight;
	return true;
}

bool Window::SetState(uint uState)
{
	return this->uHandle && SysCall(SYS_WINDOW_SETSTATE, this->uHandle, uState) != 0;
}

bool Window::SetTitle(const char *sTitle)
{
	return this->uHandle && SysCall(SYS_WINDOW_SETTITLE, this->uHandle, (uintptr_t)sTitle) != 0;
}

bool Window::Activate(void)
{
	return this->uHandle && SysCall(SYS_WINDOW_ACTIVATE, this->uHandle) != 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Window::Draw(uint uX, uint uY, uint uWidth, uint uHeight)
{
	return this->uHandle && SysCall(SYS_WINDOW_DRAW, this->uHandle, uX, uY, uWidth, uHeight) != 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
