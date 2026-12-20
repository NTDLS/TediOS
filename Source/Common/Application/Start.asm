; Start of every TediOS application. This object must be linked first, because
; the kernel expects the header below at the very beginning of the file.
[BITS 64]
DEFAULT REL
SECTION .text

EXTERN _code, _bss, _end

; Must match APPLICATIONHEADER in "Common/SysCall.H".
header:
    dd 0x49444554                      ; APPLICATION_MAGIC, "TEDI"
    dd SYSCALL_VERSION                 ; Passed in by ApplicationBuilder.
    dd APPLICATION_FLAGS                   ; Passed in by ApplicationBuilder.
    dd 0
    dq _code
    dq _bss
    dq _end
    dq start

;--------------------------------------------------------------------------------------------------------------

; The kernel starts the application here, in user mode and on the stack of the application, which is at a multiple of 16: C
; expects that at every call. There is nothing to return to, so this must end with a call to Exit().
start:
    extern ApplicationMain, Exit
    call ApplicationMain
    mov edi, eax
    call Exit

;--------------------------------------------------------------------------------------------------------------

; extern "C" uintptr_t SysCall(uint uNumber, uintptr_t uP1, uintptr_t uP2, uintptr_t uP3, uintptr_t uP4, uintptr_t uP5)
; C has the parameters in RDI, RSI, RDX, RCX, R8 and R9. The kernel takes them where they are, but the processor puts the
; return address in RCX, so that one moves. The kernel keeps all registers except RAX, RCX and R11.
global $SysCall
$SysCall:
    mov eax, edi
    mov r10, rcx
    syscall
    ret
