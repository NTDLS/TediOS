; Start of every TediOS program. This object must be linked first, because
; the kernel expects the header below at the very beginning of the file.
[BITS 32]
SECTION .text ; Must be explicit, or NASM 2.05 loses the global symbols in COFF output.

EXTERN __code, __bss, __end

; Must match PROGRAMHEADER in "Common/SysCall.H".
header:
    dd 0x49444554                      ; PROGRAM_MAGIC, "TEDI"
    dd SYSCALL_VERSION                 ; Passed in by BuildProgram.bat.
    dd __code
    dd __bss
    dd __end
    dd start
    dd PROGRAM_FLAGS                   ; Passed in by BuildProgram.bat.

;--------------------------------------------------------------------------------------------------------------

; The kernel starts the program here, in user mode and on the stack of the program.
; There is nothing to return to, so this must end with a call to Exit().
start:
    extern _ProgramMain, _Exit
    call _ProgramMain
    push eax
    call _Exit

;--------------------------------------------------------------------------------------------------------------

; extern "C" uint SysCall(uint uNumber, uint uP1, uint uP2, uint uP3, uint uP4, uint uP5)
global _SysCall
_SysCall:
    push ebx
    push esi
    push edi
    mov eax, [esp+16]
    mov ebx, [esp+20]
    mov ecx, [esp+24]
    mov edx, [esp+28]
    mov esi, [esp+32]
    mov edi, [esp+36]
    int 0x80
    pop edi
    pop esi
    pop ebx
    ret
