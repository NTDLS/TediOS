/*
    The functions of math.h. The rounding ones use SSE2, the others the x87 instructions, which have 64 bits of precision: the result
    of a double is then exact, or one bit off. The scheduler saves the x87 registers of each thread with FXSAVE.
*/
#include "math.h"

#define WHOLE_LIMIT	4503599627370496.0	//2^52: from here on, every double is a whole number.
#define X87_C2		0x0400				//The status bit that says fprem or fsin is not finished.

double fabs(double x)	{ return __builtin_fabs(x); }
double sqrt(double x)	{ double r; __asm__("sqrtsd %1, %0" : "=x"(r) : "x"(x)); return r; }

double trunc(double x)
{
	return (isnan(x) || fabs(x) >= WHOLE_LIMIT) ? x : (double)(long long)x;
}

double floor(double x)
{
	const double t = trunc(x);
	return (t > x) ? t - 1.0 : t;
}

double ceil(double x)
{
	const double t = trunc(x);
	return (t < x) ? t + 1.0 : t;
}

//The rest after dividing by y, with the sign of x. fprem does a part of it each time, until C2 is clear.
double fmod(double x, double y)
{
	long double r = x;
	unsigned short uStatus;
	do {
		__asm__("fprem; fnstsw %1" : "+t"(r), "=a"(uStatus) : "u"((long double)y));
	} while(uStatus & X87_C2);
	return (double)r;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//y * log2(x).
static long double YLog2X(long double y, long double x)
{
	long double r;
	__asm__("fyl2x" : "=t"(r) : "0"(x), "u"(y) : "st(1)");
	return r;
}

//2 to the power x: f2xm1 does the part after the point, fscale adds the whole part.
static long double Exp2(long double x)
{
	if(isinf(x))
	{
		return (x > 0) ? x : 0.0L;
	}
	long double whole, r;
	__asm__("frndint" : "=t"(whole) : "0"(x));
	__asm__("f2xm1" : "=t"(r) : "0"(x - whole));
	__asm__("fscale" : "=t"(r) : "0"(r + 1.0L), "u"(whole));
	return r;
}

static long double Ln(long double x)
{
	return YLog2X(0.693147180559945309417232121458176568L, x);
}

double log(double x)	{ return (double)Ln(x); }
double log2(double x)	{ return (double)YLog2X(1.0L, x); }
double log10(double x)	{ return (double)YLog2X(0.301029995663981195213738894724493027L, x); }
double exp(double x)	{ return (double)Exp2(x * 1.44269504088896340735992468100189214L); }

double pow(double x, double y)
{
	if(y == 0 || x == 1)
	{
		return 1.0;
	}
	if(isnan(x) || isnan(y))
	{
		return x + y;
	}
	const int bWhole = (trunc(y) == y);
	const int bOdd = bWhole && fabs(y) < 9007199254740992.0 && ((long long)y & 1);
	if(x == 0)
	{
		const double r = (y > 0) ? 0.0 : HUGE_VAL;
		return (bOdd && signbit(x)) ? -r : r;
	}
	if(x < 0 && !bWhole)
	{
		return NAN;
	}
	const long double r = Exp2(YLog2X(y, fabs(x)));
	return (double)((x < 0 && bOdd) ? -r : r);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//fsin, fcos and fptan only take |x| < 2^63. Larger values have no meaningful angle left in a double.
#define TRIG(instruction, x) ({ long double r; \
	if(isinf(x) || fabs(x) >= 9.2e18) { r = NAN; } else { __asm__(instruction : "=t"(r) : "0"((long double)(x))); } (double)r; })

double sin(double x)	{ return TRIG("fsin", x); }
double cos(double x)	{ return TRIG("fcos", x); }
double tan(double x)	{ return TRIG("fptan; fstp %%st(0)", x); }

double atan2(double y, double x)
{
	long double r;
	__asm__("fpatan" : "=t"(r) : "0"((long double)x), "u"((long double)y) : "st(1)");
	return (double)r;
}

double atan(double x)	{ return atan2(x, 1.0); }
double asin(double x)	{ return (fabs(x) > 1) ? NAN : atan2(x, sqrt((1.0 - x) * (1.0 + x))); }
double acos(double x)	{ return (fabs(x) > 1) ? NAN : atan2(sqrt((1.0 - x) * (1.0 + x)), x); }

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Very small values give x itself, where the formulas would lose all digits.
double sinh(double x)
{
	if(fabs(x) < 1e-8)
	{
		return x;
	}
	const long double e = Exp2(x * 1.44269504088896340735992468100189214L);
	return (double)((e - 1.0L / e) / 2);
}

double cosh(double x)
{
	const long double e = Exp2(x * 1.44269504088896340735992468100189214L);
	return (double)((e + 1.0L / e) / 2);
}

double tanh(double x)
{
	if(fabs(x) < 1e-8)
	{
		return x;
	}
	if(fabs(x) > 25)
	{
		return (x > 0) ? 1.0 : -1.0;
	}
	const long double e = Exp2(2 * x * 1.44269504088896340735992468100189214L);
	return (double)((e - 1) / (e + 1));
}

double asinh(double x)
{
	if(fabs(x) < 1e-8)
	{
		return x;
	}
	const long double a = fabs(x);
	const long double r = Ln(a + sqrt((double)(a * a + 1)));
	return (double)((x < 0) ? -r : r);
}

double acosh(double x)
{
	return (x < 1) ? NAN : (double)Ln(x + sqrt((double)((long double)x * x - 1)));
}

double atanh(double x)
{
	if(fabs(x) < 1e-8)
	{
		return x;
	}
	return (fabs(x) > 1) ? NAN : (double)(Ln((1.0L + x) / (1.0L - x)) / 2);
}
