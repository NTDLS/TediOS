/*
    The complex functions for a long double. newlib only has them for systems where that is the same as a double, but its casinl() and others need
        them everywhere. They are also right for the 80 bits of x86: they only use functions for a long double. cargl() did not, so it is here.
*/
#include <complex.h>
#include <math.h>

long double cargl(long double complex z)
{
	return atan2l(cimagl(z), creall(z));
}

#define _LDBL_EQ_DBL
#include "Original/libm/complex/cephes_subrl.c"
#include "Original/libm/complex/catanl.c"
#include "Original/libm/complex/ccoshl.c"
#include "Original/libm/complex/ccosl.c"
#include "Original/libm/complex/cexpl.c"
#include "Original/libm/complex/clogl.c"
#include "Original/libm/complex/cpowl.c"
#include "Original/libm/complex/cprojl.c"
#include "Original/libm/complex/csinhl.c"
#include "Original/libm/complex/csinl.c"
#include "Original/libm/complex/csqrtl.c"
#include "Original/libm/complex/ctanhl.c"
#include "Original/libm/complex/ctanl.c"
