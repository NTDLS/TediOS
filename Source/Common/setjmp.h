////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEDIOS_SETJMP_H_
#define _TEDIOS_SETJMP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Jumping back to a function that is still running, out of everything it has called:

        static jmp_buf Place;
        if(setjmp(Place) == 0)
        {
            Read();     //Somewhere in it: longjmp(Place, 1);
        }
        else{
            //longjmp() came back here.
        }

    Destructors of the functions in between do not run. Make variables "volatile" that change after setjmp() and are used
        after the jump.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Types.H"

typedef struct _tag_Jump_Buffer {
	uintptr_t uRegisters[8]; //rbx, rbp, r12 to r15, rsp and the address, see setjmp.S.
} jmp_buf[1];

extern "C" int setjmp(jmp_buf Place) __attribute__((returns_twice)); //0, or the value of longjmp() when that came back here.
extern "C" void longjmp(jmp_buf Place, int iValue) __attribute__((noreturn)); //A value of 0 becomes 1.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
