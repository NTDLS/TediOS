////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Formatted text: snprintf() to a buffer, and FormatText() for printf(), which the kernel and the application API each
        define for their own screen. See FormatText() for what is supported.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifndef _SPRINTF_C
#define _SPRINTF_C

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "STDLib.H"
#include "SPrintF.H"
#include "Float.H"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes uValue as hexadecimal digits, returns the length.
//Digits of a 64-bit number, in any base up to 16.
static void Int64ToText(ui64 uValue, bool bNegative, uint uBase, bool bUpperCase, char *sOut)
{
	const char *sDigits = bUpperCase ? "0123456789ABCDEF" : "0123456789abcdef";
	char sReversed[24];
	int iCount = 0;
	do {
		sReversed[iCount++] = sDigits[uValue % uBase];
		uValue /= uBase;
	} while(uValue);
	if(bNegative)
	{
		*sOut++ = '-';
	}
	while(iCount > 0)
	{
		*sOut++ = sReversed[--iCount];
	}
	*sOut = '\0';
}

static int HexToText(uint uValue, char *sOut, bool bUpperCase)
{
	const char *sDigits = bUpperCase ? "0123456789ABCDEF" : "0123456789abcdef";
	char sReversed[8];
	int iLength = 0;

	do {
		sReversed[iLength++] = sDigits[uValue & 0x0F];
	} while((uValue >>= 4) > 0);

	for(int iPos = 0; iPos < iLength; iPos++)
	{
		sOut[iPos] = sReversed[(iLength - 1) - iPos];
	}
	sOut[iLength] = '\0';

	return iLength;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Collects the text, to pass it on in pieces instead of one character at a time.
typedef struct _tag_Text_Output {
	TEXTWRITER Writer;
	void *pContext;
	char sPiece[256];
	int iPieceLength;
	int iLength;		//Of all the text so far.
} TEXTOUTPUT;

static void Flush(TEXTOUTPUT *pOut)
{
	if(pOut->iPieceLength > 0)
	{
		pOut->sPiece[pOut->iPieceLength] = '\0';
		pOut->Writer(pOut->sPiece, pOut->pContext);
		pOut->iPieceLength = 0;
	}
}

static void AddChar(TEXTOUTPUT *pOut, char cChar)
{
	if(pOut->iPieceLength == sizeof(pOut->sPiece) - 1)
	{
		Flush(pOut);
	}
	pOut->sPiece[pOut->iPieceLength++] = cChar;
	pOut->iLength++;
}

static void AddPart(TEXTOUTPUT *pOut, const char *sText, int iLength)
{
	for(int iChar = 0; iChar < iLength; iChar++)
	{
		AddChar(pOut, sText[iChar]);
	}
}

static void AddText(TEXTOUTPUT *pOut, const char *sText)
{
	for(sText = sText ? sText : "(null)"; *sText; sText++)
	{
		AddChar(pOut, *sText);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
	Formats text of any length, and passes it to Writer in one or more pieces. Returns the length of all of them.

	Supports: %s %c %d %l %u %x %X %p %f %%
	%.2f sets the number of decimal places (15 at most), and %.20s how much of a text is used at most. %8u and %08u set the minimum
	width of a number, and %20s that of a text. %-20s and %-8u put the spaces after it instead. A * takes the number from the
	arguments, as int: %-*.*s. %llu, %lld and %llx (or with one l) take 64 bits, like ui64.
*/
static void AddPadded(TEXTOUTPUT *pOut, const char *sValue, int iMinWidth, char cPadWith, bool bLeft = false, int iMaxLength = 0x7FFFFFFF)
{
	int iLength = 0;
	while(iLength < iMaxLength && sValue[iLength]) //Such a text can have no zero at its end.
	{
		iLength++;
	}
	const int iText = iLength;
	if(bLeft)
	{
		AddPart(pOut, sValue, iText);
		for(; iLength < iMinWidth; iLength++)
		{
			AddChar(pOut, ' ');
		}
		return;
	}
	const bool bMinus = cPadWith == '0' && *sValue == '-';
	if(bMinus)
	{
		AddChar(pOut, '-'); //-0042, not 00-42.
	}
	for(; iLength < iMinWidth; iLength++)
	{
		AddChar(pOut, cPadWith);
	}
	AddPart(pOut, sValue + (bMinus ? 1 : 0), iText - (bMinus ? 1 : 0));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A number in the format, or a * for the next argument. The list is changed for the caller too.
static int TakeNumber(const char **psFormat, va_list *pArgs)
{
	int iValue = 0;
	if(**psFormat == '*')
	{
		(*psFormat)++;
		return va_arg(*pArgs, int);
	}
	for(; isdigit(**psFormat); (*psFormat)++)
	{
		iValue = (iValue * 10) + (**psFormat - '0');
	}
	return iValue;
}

int FormatText(TEXTWRITER Writer, void *pContext, const char *sFormat, va_list args)
{
	TEXTOUTPUT Out;
	Out.Writer = Writer;
	Out.pContext = pContext;
	Out.iPieceLength = 0;
	Out.iLength = 0;
	va_list Arguments; //As a parameter it can be a pointer, which TakeNumber() could not change.
	va_copy(Arguments, args);

	for(; *sFormat; sFormat++)
	{
		if(*sFormat != '%')
		{
			AddChar(&Out, *sFormat);
			continue;
		}
		sFormat++;

		bool bLeft = false;
		if(*sFormat == '-')
		{
			bLeft = true;
			sFormat++;
		}
		char cPadWith = ' ';
		if(*sFormat == '0' && !bLeft)
		{
			cPadWith = '0';
			sFormat++;
		}

		int iMinWidth = TakeNumber(&sFormat, &Arguments);
		if(iMinWidth < 0) //Only with a *.
		{
			bLeft = true;
			iMinWidth = -iMinWidth;
		}
		int iPrecision = -1;
		if(*sFormat == '.')
		{
			sFormat++;
			iPrecision = TakeNumber(&sFormat, &Arguments);
		}
		const ushort iDecPlaces = (iPrecision < 0) ? 8 : iPrecision;

		bool b64 = false; //%ll and %l before d, u, x or X.
		if(sFormat[0] == 'l' && (sFormat[1] == 'l' || sFormat[1] == 'd' || sFormat[1] == 'u' || sFormat[1] == 'x' || sFormat[1] == 'X'))
		{
			b64 = true;
			sFormat += (sFormat[1] == 'l') ? 2 : 1;
		}

		char sValue[_CVTBUFSIZE]; //Large enough for any number.
		if(b64 && (*sFormat == 'd' || *sFormat == 'u' || *sFormat == 'x' || *sFormat == 'X'))
		{
			const ui64 uValue = va_arg(Arguments, ui64);
			const bool bNegative = *sFormat == 'd' && (si64)uValue < 0;
			const uint uBase = (*sFormat == 'x' || *sFormat == 'X') ? 16 : 10;
			Int64ToText(bNegative ? (ui64)(-(si64)uValue) : uValue, bNegative, uBase, *sFormat == 'X', sValue);
			AddPadded(&Out, sValue, iMinWidth, cPadWith, bLeft);
			continue;
		}
		switch(*sFormat)
		{
			case '%':
				AddChar(&Out, '%');
				break;
			case 's':
			{
				const char *sText = va_arg(Arguments, const char *);
				AddPadded(&Out, sText ? sText : "(null)", iMinWidth, ' ', bLeft, (iPrecision < 0) ? 0x7FFFFFFF : iPrecision);
				break;
			}
			case 'c':
				AddChar(&Out, (char)va_arg(Arguments, int));
				break;
			case 'd':
			case 'l':
				itoa(va_arg(Arguments, int), sValue);
				AddPadded(&Out, sValue, iMinWidth, cPadWith, bLeft);
				break;
			case 'u':
				utoa(va_arg(Arguments, uint), sValue);
				AddPadded(&Out, sValue, iMinWidth, cPadWith, bLeft);
				break;
			case 'x':
			case 'X':
				(void)HexToText(va_arg(Arguments, uint), sValue, *sFormat == 'X');
				AddPadded(&Out, sValue, iMinWidth, cPadWith, bLeft);
				break;
			case 'p':
			{
				//At least 8 digits, and 16 if the address does not fit in them. In two parts, HexToText() takes 32 bits.
				const uintptr_t uAddress = (uintptr_t)va_arg(Arguments, void *);
				const uint uHigh = (uint)(uAddress >> 16 >> 16);
				if(uHigh)
				{
					(void)HexToText(uHigh, sValue, true);
					AddPadded(&Out, sValue, 8, '0');
				}
				(void)HexToText((uint)uAddress, sValue, true);
				AddPadded(&Out, sValue, 8, '0');
				break;
			}
#ifndef KERNEL //It has no floating point.
			case 'f':
				ftoa(va_arg(Arguments, double), iDecPlaces, sValue);
				AddPadded(&Out, sValue, iMinWidth, cPadWith, bLeft);
				break;
#endif
			case '\0':
				sFormat--; //The text ends with a %, do not read past its end.
				break;
		}
	}

	va_end(Arguments);
	Flush(&Out);
	return Out.iLength;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Text_Buffer {
	char *sPosition;
	uint uAvailable; //Without the terminating null.
} TEXTBUFFER;

static void WriteToBuffer(const char *sText, void *pContext)
{
	TEXTBUFFER *pBuffer = (TEXTBUFFER *)pContext;
	for(; *sText && pBuffer->uAvailable > 0; pBuffer->uAvailable--)
	{
		*pBuffer->sPosition++ = *sText++;
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
	Writes at most uMaxSize characters, including the terminating null. Text that does not fit is left out.
	Returns the length of the complete text, so it did not fit if that is uMaxSize or more.
*/
int vsnprintf(char *sOut, uint uMaxSize, const char *fmt, va_list args)
{
	TEXTBUFFER Buffer;
	Buffer.sPosition = sOut;
	Buffer.uAvailable = (uMaxSize > 0) ? uMaxSize - 1 : 0;
	const int iLength = FormatText(WriteToBuffer, &Buffer, fmt, args);
	if(uMaxSize > 0)
	{
		*Buffer.sPosition = '\0';
	}
	return iLength;
}

int snprintf(char *sOut, uint uMaxSize, const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	const int iLength = vsnprintf(sOut, uMaxSize, fmt, args);
	va_end(args);
	return iLength;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
