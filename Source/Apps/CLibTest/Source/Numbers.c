////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Numbers from text, mathematics, sorting and searching.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define _GNU_SOURCE

#include <complex.h>
#include <errno.h>
#include <fenv.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <search.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "Tests.h"

#define PI_LONG			3.14159265358979323846264338327950288L
#define E_LONG			2.71828182845904523536028747135266250L
#define SQRT2_LONG		1.41421356237309504880168872420969808L
#define LN2_LONG		0.69314718055994530941723212145817657L

#define NEAR(A, B)		(fabs((double)((A) - (B))) <= 1e-14 * (1 + fabs((double)(B))))
#define NEARL(A, B)		(fabsl((A) - (B)) <= 1e-17L * (1 + fabsl(B)))

static void TestConversions(void)
{
	char *sEnd;
	CHECK(strtol("  -123abc", &sEnd, 10) == -123 && strcmp(sEnd, "abc") == 0);
	CHECK(strtol("0x7f", NULL, 0) == 127 && strtol("zz", NULL, 36) == 1295 && strtoul("-1", NULL, 10) == ULONG_MAX);
	errno = 0;
	CHECK(strtol("99999999999999999999", NULL, 10) == LONG_MAX && errno == ERANGE);
	CHECK(strtod("0.1", NULL) == 0.1 && strtod("1e308", NULL) == 1e308 && strtod("0x1.8p1", NULL) == 3.0);
	CHECK(strtod("2.2250738585072011e-308", NULL) == 2.2250738585072011e-308);
	errno = 0;
	CHECK(isinf(strtod("1e999", NULL)) && errno == ERANGE);
	CHECK(isnan(strtod("nan", NULL)) && isinf(strtod("-infinity", NULL)));
	CHECK(strtold("3.14159265358979323846264338", NULL) == PI_LONG && strtof("16777217", NULL) == 16777216.0f);
	CHECK(atoi("77") == 77 && atof("2.5") == 2.5 && atoll("-5000000000") == -5000000000ll);
	const div_t Divided = div(-7, 2);
	CHECK(Divided.quot == -3 && Divided.rem == -1);
}

static void TestMath(void)
{
	CHECK(NEAR(sin(1.0), 0.8414709848078965) && NEAR(cos(1.0), 0.5403023058681398) && NEAR(tan(1.0), 1.5574077246549023));
	CHECK(NEAR(sin(1e6), -0.34999350217129294) && NEAR(atan2(-1, -1), -2.356194490192345));
	CHECK(NEAR(asin(0.5), 0.5235987755982989) && NEAR(acos(0.5), 1.0471975511965979));
	CHECK(NEAR(exp(1.0), M_E) && NEAR(log(10.0), M_LN10) && NEAR(log2(8.0), 3) && NEAR(log10(1000.0), 3) && NEAR(expm1(1e-10), 1.00000000005e-10));
	CHECK(sqrt(2.0) == 1.4142135623730951 && NEAR(cbrt(27.0), 3) && NEAR(hypot(3, 4), 5) && NEAR(pow(2, 0.5), 1.4142135623730951));
	CHECK(NEAR(sinh(1.0), 1.1752011936438014) && NEAR(tanh(0.5), 0.46211715726000973) && NEAR(asinh(1.0), 0.881373587019543));
	CHECK(NEAR(tgamma(5.0), 24) && NEAR(lgamma(10.0), 12.801827480081469) && NEAR(erf(0.5), 0.5204998778130465) && NEAR(j0(1.0), 0.7651976865579666));
	CHECK(floor(-1.5) == -2 && ceil(-1.5) == -1 && trunc(-1.5) == -1 && round(-1.5) == -2 && rint(2.5) == 2 && fmod(7, 3) == 1);
	CHECK(lrint(2.5) == 2 && lrintf(3.5f) == 4 && lrintl(-2.5L) == -2 && llrintl(1e15L) == 1000000000000000ll);
	CHECK(lround(2.5) == 3 && lroundf(-2.5f) == -3 && lroundl(2.5L) == 3 && llroundl(-3.5L) == -4 && llround(1e15) == 1000000000000000ll);
	CHECK(fma(2, 3, 4) == 10 && remainder(5, 3) == -1 && copysign(1, -0.0) == -1 && nextafter(1, 2) > 1 && fdim(5, 3) == 2);
	int iExponent;
	CHECK(frexp(8.0, &iExponent) == 0.5 && iExponent == 4 && ldexp(0.5, 4) == 8 && ilogb(1024) == 10);
	double fWhole;
	CHECK(modf(3.25, &fWhole) == 0.25 && fWhole == 3);
	CHECK(sinf(1.0f) == 0.841470985f && sqrtf(4.0f) == 2.0f && powf(2, 10) == 1024.0f && fabsf(expf(1) - 2.7182818f) < 1e-6f);
	errno = 0;
	CHECK(isnan(sqrt(-1.0)) && isinf(exp(1000)) && isinf(log(0.0)) && errno == ERANGE);

	CHECK(NEARL(sinl(1.0L), 0.841470984807896506652502321630298999623L) && NEARL(expl(1.0L), E_LONG) && NEARL(sqrtl(2.0L), SQRT2_LONG));
	CHECK(NEARL(logl(2.0L), LN2_LONG) && NEARL(powl(2.0L, 0.5L), SQRT2_LONG) && NEARL(atanl(1.0L) * 4, PI_LONG) && NEARL(cbrtl(27.0L), 3.0L));
	CHECK(NEARL(tgammal(6.0L), 120.0L) && frexpl(8.0L, &iExponent) == 0.5L && iExponent == 4);

	const double complex fSquare = csqrt(-4.0);
	CHECK(NEAR(creal(fSquare), 0) && NEAR(cimag(fSquare), 2));
	const double complex fPower = cexp(I * M_PI);
	CHECK(NEAR(creal(fPower), -1) && NEAR(cimag(fPower), 0) && NEAR(cabs(3 + 4 * I), 5));
	volatile double complex fProduct = 1 + 2 * I;
	fProduct = fProduct * (3 - I);
	CHECK(fProduct == 5 + 5 * I);
	const long double complex fLong = csqrtl(-4.0L + 0.0L * I);
	CHECK(NEARL(creall(fLong), 0.0L) && NEARL(cimagl(fLong), 2.0L));
	CHECK(NEARL(cimagl(clogl(-1.0L + 0.0L * I)), PI_LONG) && NEARL(cargl(1.0L + 1.0L * I), (PI_LONG / 4)) && NEARL(creall(cexpl(0.0L * I)), 1.0L));

	CHECK(fegetround() == FE_TONEAREST);
	volatile double fNumber = 2.1; //Otherwise the compiler calculates it.
	CHECK(fesetround(FE_UPWARD) == 0 && rint(fNumber) == 3 && fesetround(FE_TONEAREST) == 0 && rint(fNumber) == 2);
	feclearexcept(FE_ALL_EXCEPT);
	volatile double fZero = 0;
	volatile double fInfinite = 1 / fZero;
	CHECK(isinf(fInfinite) && fetestexcept(FE_DIVBYZERO));
	feclearexcept(FE_ALL_EXCEPT);
}

static int CompareNumbers(const void *pA, const void *pB)
{
	const int iA = *(const int *)pA;
	const int iB = *(const int *)pB;
	return (iA > iB) - (iA < iB);
}

static void TestSorting(void)
{
	static int iNumbers[10000];
	int bSorted = 1;
	int bFound = 1;
	srand(1);
	for(int iIndex = 0; iIndex < 10000; iIndex++)
	{
		iNumbers[iIndex] = rand() % 5000;
	}
	qsort(iNumbers, 10000, sizeof(int), CompareNumbers);
	for(int iIndex = 1; iIndex < 10000; iIndex++)
	{
		bSorted &= iNumbers[iIndex - 1] <= iNumbers[iIndex];
		bFound &= bsearch(&iNumbers[iIndex], iNumbers, 10000, sizeof(int), CompareNumbers) != NULL;
	}
	CHECK(bSorted && bFound);

	CHECK(hcreate(16) != 0);
	ENTRY Item = { strdup("key"), (void *)5 };
	hsearch(Item, ENTER);
	Item.data = NULL;
	const ENTRY *pFound = hsearch(Item, FIND);
	CHECK(pFound && pFound->data == (void *)5);
	hdestroy();
}

static void TestMemory(void)
{
	static const size_t uAlignments[] = { 16, 32, 64, 256, 4096, 65536 };
	void *pBlocks[60];
	int bGood = 1;
	for(int iRound = 0; iRound < 50; iRound++)
	{
		for(int iBlock = 0; iBlock < 60; iBlock++)
		{
			const size_t uAlignment = uAlignments[(iBlock + iRound) % 6];
			const size_t uBytes = 1 + (iBlock * 977 + iRound * 131) % 9000;
			pBlocks[iBlock] = NULL;
			bGood &= posix_memalign(&pBlocks[iBlock], uAlignment, uBytes) == 0 && ((uintptr_t)pBlocks[iBlock] & (uAlignment - 1)) == 0;
			memset(pBlocks[iBlock], iBlock, uBytes);
		}
		for(int iBlock = 0; iBlock < 60; iBlock++)
		{
			const size_t uBytes = 1 + (iBlock * 977 + iRound * 131) % 9000;
			const unsigned char *pBytes = pBlocks[iBlock];
			bGood &= pBytes[0] == iBlock && pBytes[uBytes - 1] == iBlock;
		}
		//In another order than they were made, so that free blocks join on both sides.
		for(int iBlock = 0; iBlock < 60; iBlock++)
		{
			free(pBlocks[iBlock * 7 % 60]);
		}
	}
	CHECK(bGood);
	void *pNothing = malloc(0);
	CHECK(pNothing != NULL);
	free(pNothing);
	volatile size_t uTooMany = (size_t)-100;	//Otherwise the compiler warns about it.
	errno = 0;
	CHECK(malloc(uTooMany) == NULL && errno == ENOMEM);
	CHECK(calloc(uTooMany / 2, 4) == NULL);
	char *pText = malloc(10);
	strcpy(pText, "abc");
	pText = realloc(pText, 100000);
	CHECK_TEXT(pText, "abc");
	free(pText);
}

void TestNumbers(void)
{
	TestConversions();
	TestMath();
	TestSorting();
	TestMemory();
}
