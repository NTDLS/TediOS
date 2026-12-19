////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Floating point functions: rounding, splitting, and conversion to text.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifndef KERNEL //It has no floating point, see "Toolchain.bat".

#include "Types.H"
#include "Float.H"
#include "StdLib.H"
#include "String.H"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

double ceil(double x)
{
	double val;
	return modf(x, &val) > 0 ? val + 1.0 : val;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

double floor(double x)
{
	volatile short cw, cwtmp;

	__asm__ volatile ("fnstcw %0" : "=m" (cw) : );
	/* rounding down */
	cwtmp = (cw & 0xf3ff) | 0x0400;
	__asm__ volatile ("fldcw %0" : : "m" (cwtmp));
	/* x = floor of x */
	__asm__ volatile ("frndint" : "=t" (x) : "0" (x));
	__asm__ volatile ("fldcw %0" : : "m" (cw));
	return (x);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

double modf(double value, double *iptr)
{
	register double ipart = floor(value);
	*iptr = ipart;
	return value - ipart;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Removes the last digit of an integer, and returns it as a character.
static char TakeDigit(double *dInteger)
{
	const double dRest = floor(*dInteger / 10);
	int iDigit = (int)(*dInteger - (dRest * 10));
	*dInteger = dRest;

	//Numbers with more digits than a double can hold are not exact.
	return '0' + ((iDigit < 0) ? 0 : (iDigit > 9) ? 9 : iDigit);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


/*
	Writes a number with the given number of decimal places, at most FTOA_MAX_DECIMALS. Returns the length.
	The text can be up to _CVTBUFSIZE in size, including the terminating null.
*/
int ftoa(double dValue, ushort iDeciPlaces, char *sOut)
{
	const bool bNegative = dValue < 0;
	int iWPos = 0;

	if(dValue != dValue) //Only true for "not a number".
	{
		strcpy(sOut, "nan");
		return 3;
	}
	if(dValue > DBL_MAX || dValue < -DBL_MAX)
	{
		strcpy(sOut, bNegative ? "-inf" : "inf");
		return strlen(sOut);
	}
	if(iDeciPlaces > FTOA_MAX_DECIMALS)
	{
		iDeciPlaces = FTOA_MAX_DECIMALS;
	}

	double dScale = 1; //10 to the power of iDeciPlaces.
	for(ushort iDec = 0; iDec < iDeciPlaces; iDec++)
	{
		dScale *= 10;
	}

	//Split the number in two integers: the part before the decimal point, and all of the decimals.
	double dIntPart = 0;
	const double dFraction = modf(fabs(dValue), &dIntPart);
	const long double dScaled = (long double)dFraction * dScale; //A double could already round 0.995 up here.
	double dDecimals = floor((double)dScaled);
	if(dScaled - dDecimals >= 0.5)
	{
		dDecimals++;
	}
	if(dDecimals >= dScale) //The decimals were rounded up to the next integer, like 0.999 to 1.00.
	{
		dDecimals = 0;
		dIntPart++;
	}

	//Write it from right to left, and then reverse it.
	for(ushort iDec = 0; iDec < iDeciPlaces; iDec++)
	{
		sOut[iWPos++] = TakeDigit(&dDecimals);
	}
	if(iDeciPlaces > 0)
	{
		sOut[iWPos++] = '.';
	}
	do {
		sOut[iWPos++] = TakeDigit(&dIntPart);
	} while(dIntPart > 0);
	if(bNegative)
	{
		sOut[iWPos++] = '-';
	}
	sOut[iWPos] = '\0';
	ReverseString(sOut, iWPos);

	return iWPos;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


double fabs(double dValue)
{
	return dValue >= 0 ? dValue : -dValue;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#endif //KERNEL
