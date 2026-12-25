////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_TEXTINPUT_CPP_
#define _API_TEXTINPUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TextInput.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "TextInput.h"
#include "PipedProcess.h"
#include "Keyboard.h"
#include "Heap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TextInput::TextInput(void)
{
	this->bPipe = false;
	this->bFailed = false;
	this->pBuffer = NULL;
	this->uFilled = 0;
	this->uPosition = 0;
	this->pLine = NULL;
	this->uLineSize = 0;
	this->uLineLength = 0;
}

TextInput::~TextInput(void)
{
	free(this->pBuffer);
	free(this->pLine);
}

bool TextInput::Open(const char *sPath)
{
	this->Source.Close();
	this->bPipe = (sPath == NULL);
	this->bFailed = false;
	this->uFilled = 0;
	this->uPosition = 0;
	return this->bPipe ? HasPipeInput() : this->Source.Open(sPath, FILE_READ);
}

uint TextInput::Read(void *pOut, uint uBytes)
{
	if(Keyboard::KillCommand())
	{
		return 0;
	}
	const uint uGot = this->bPipe ? GetPipeInput(pOut, uBytes) : this->Source.Read(pOut, uBytes);
	if(uGot == FILE_ERROR)
	{
		this->bFailed = true;
		return 0;
	}
	return uGot;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextInput::AddToLine(const char *pText, uint uBytes)
{
	if(this->uLineLength + uBytes + 1 > this->uLineSize)
	{
		const uint uSize = (this->uLineLength + uBytes + 1) * 2;
		char *pMore = (char *)realloc(this->pLine, uSize);
		if(!pMore)
		{
			this->bFailed = true;
			return false;
		}
		this->pLine = pMore;
		this->uLineSize = uSize;
	}
	memcpy(this->pLine + this->uLineLength, pText, uBytes);
	this->uLineLength += uBytes;
	this->pLine[this->uLineLength] = '\0';
	return true;
}

const char *TextInput::ReadLine(uint *pLength)
{
	this->pBuffer = this->pBuffer ? this->pBuffer : (char *)malloc(TEXTINPUT_BUFFER);
	this->uLineLength = 0;
	bool bAny = false;
	bool bEnd = false;
	if(!this->pBuffer || !this->AddToLine("", 0))
	{
		this->bFailed = true;
		return NULL;
	}
	while(!bEnd)
	{
		if(this->uPosition == this->uFilled)
		{
			this->uPosition = 0;
			this->uFilled = this->Read(this->pBuffer, TEXTINPUT_BUFFER);
			if(!this->uFilled)
			{
				break;
			}
		}
		bAny = true;
		const char *pStart = this->pBuffer + this->uPosition;
		uint uBytes = 0;
		while(this->uPosition < this->uFilled && !bEnd)
		{
			bEnd = this->pBuffer[this->uPosition++] == '\n';
			uBytes += bEnd ? 0 : 1;
		}
		if(!this->AddToLine(pStart, uBytes))
		{
			return NULL;
		}
	}
	if(this->uLineLength && this->pLine[this->uLineLength - 1] == '\r')
	{
		this->pLine[--this->uLineLength] = '\0';
	}
	*pLength = this->uLineLength;
	return bAny ? this->pLine : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
