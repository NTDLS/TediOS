; Start of every TediOS application.
[BITS 64]
DEFAULT REL
SECTION .text

; The kernel starts the application here, in user mode and on the stack of the application, which is at a multiple of 16: C
; expects that at every call. There is nothing to return to, so this must end with a call to Exit().
global start
start:
    extern ApplicationMain, Exit
    call ApplicationMain
    mov edi, eax
    call [rel Exit wrt ..got]    ; It is in a library.
