///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FORMSURFACE_CPP_
#define _API_FORMSURFACE_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of FormSurface.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "FormSurface.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FormSurface::FormSurface(void)
{
	this->uHandle = 0;
	this->pPixels = NULL;
	this->iX = 0;
	this->iY = 0;
	this->uWidth = 0;
	this->uHeight = 0;
}

FormSurface::~FormSurface(void)
{
	this->Destroy();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FormSurface::Create(int iX, int iY, uint uWidth, uint uHeight, const char *sTitle, uint uFlags)
{
	this->Destroy();

	FORMCREATE Create;
	memset(&Create, 0, sizeof(Create));
	Create.iX = iX;
	Create.iY = iY;
	Create.uWidth = uWidth;
	Create.uHeight = uHeight;
	Create.uFlags = uFlags;
	for(uint uChar = 0; sTitle && sTitle[uChar] && uChar < FORM_TITLE_SIZE - 1; uChar++)
	{
		Create.sTitle[uChar] = sTitle[uChar];
	}

	this->uHandle = SysCall(SYS_FORM_CREATE, (uintptr_t)&Create);
	if(this->uHandle)
	{
		this->pPixels = (uint *)SysCall(SYS_FORM_GETPIXELS, this->uHandle);
		this->iX = iX;
		this->iY = iY;
		this->uWidth = uWidth;
		this->uHeight = uHeight;
	}
	return this->uHandle != 0;
}

void FormSurface::Destroy(void)
{
	if(this->uHandle)
	{
		SysCall(SYS_FORM_DESTROY, this->uHandle);
		this->uHandle = 0;
		this->pPixels = NULL;
	}
}

bool FormSurface::IsOpen(void)
{
	return this->uHandle != 0;
}

uint FormSurface::Handle(void)
{
	return this->uHandle;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FormSurface::SetBounds(int iX, int iY, uint uWidth, uint uHeight)
{
	if(!this->uHandle || !SysCall(SYS_FORM_SETBOUNDS, this->uHandle, (uint)iX, (uint)iY, uWidth, uHeight))
	{
		return false;
	}
	if(uWidth != this->uWidth || uHeight != this->uHeight)
	{
		this->pPixels = (uint *)SysCall(SYS_FORM_GETPIXELS, this->uHandle);
	}
	this->iX = iX;
	this->iY = iY;
	this->uWidth = uWidth;
	this->uHeight = uHeight;
	return true;
}

bool FormSurface::SetState(uint uState)
{
	return this->uHandle && SysCall(SYS_FORM_SETSTATE, this->uHandle, uState) != 0;
}

bool FormSurface::SetTitle(const char *sTitle)
{
	return this->uHandle && SysCall(SYS_FORM_SETTITLE, this->uHandle, (uintptr_t)sTitle) != 0;
}

bool FormSurface::Activate(void)
{
	return this->uHandle && SysCall(SYS_FORM_ACTIVATE, this->uHandle) != 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FormSurface::Draw(uint uX, uint uY, uint uWidth, uint uHeight)
{
	return this->uHandle && SysCall(SYS_FORM_DRAW, this->uHandle, uX, uY, uWidth, uHeight) != 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
