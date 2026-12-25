; The entry point of the kernel. The boot loader (Images/Source/Loader.asm) loads the kernel to 1 MB and jumps here,
; in 32-bit protected mode with interrupts off. EAX is BOOTINFO_MAGIC, and EBX the address of the BOOTINFO (BootInfo.h).
;
; The first part is still 32-bit: it switches the processor to 64-bit mode, which needs page tables. These map the first
; 4 GB at their own address, until Paging_Install() makes the real ones.

STACKSIZE       equ 0x8000             ; 32 KB.

KERNEL_CODE     equ 0x08               ; The selectors, see "GDT.H".
KERNEL_DATA     equ 0x10
USER_DATA       equ 0x23
USER_CODE       equ 0x2B

PAGE_TABLE      equ 0x003              ; Present and writable.
PAGE_LARGE      equ 0x083              ; The same, and it is a page of 2 MB.
MSR_EFER        equ 0xC0000080
EFER_LONG_MODE  equ 0x100
CR4_PAE         equ 0x20
CR0_PAGING      equ 0x80000000

[BITS 32]
SECTION .text
global start
start:
    jmp stublet

; The loader looks for this header in the first 64 bytes, at an address that is a multiple of 4. The linker script
; fills in the symbols.
ALIGN 4
    KERNEL_MAGIC equ 'KRNL'
    EXTERN _bss, _end
    dd KERNEL_MAGIC
    dd _end                            ; The end of the memory of the kernel. The loader puts files after it.

stublet:
    ; The zeroed data (.bss) is not in the file, so it can contain anything. Both ends are at the start of a page.
    mov esi, eax                       ; BOOTINFO_MAGIC.
    mov ebp, ebx                       ; The BOOTINFO.
    mov edi, _bss
    mov ecx, _end
    sub ecx, edi
    shr ecx, 2
    xor eax, eax
    cld
    rep stosd
    mov esp, sys_stack+STACKSIZE       ; In the zeroed data.

    ; Processors before the Pentium do not have CPUID: then bit 21 of the flags can not be changed.
    pushfd
    pop eax
    mov ecx, eax
    xor eax, 0x200000
    push eax
    popfd
    pushfd
    pop eax
    cmp eax, ecx
    je no_long_mode

    mov eax, 0x80000000                ; The highest number of these.
    cpuid
    cmp eax, 0x80000001
    jb no_long_mode
    mov eax, 0x80000001
    cpuid
    test edx, 1 << 29
    jz no_long_mode

    ; Four levels of tables. One entry in the first and 4 in the second are enough for 4 GB, with pages of 2 MB.
    mov dword [boot_level4], boot_level3 + PAGE_TABLE
    mov edi, boot_level3
    mov eax, boot_level2 + PAGE_TABLE
    mov ecx, 4
.Level3:
    mov [edi], eax
    add eax, 4096
    add edi, 8
    loop .Level3

    mov edi, boot_level2
    mov eax, PAGE_LARGE
    mov ecx, 4 * 512
.Level2:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .Level2

    mov eax, cr4
    or eax, CR4_PAE
    mov cr4, eax
    mov eax, boot_level4
    mov cr3, eax
    mov ecx, MSR_EFER
    rdmsr
    or eax, EFER_LONG_MODE
    wrmsr
    mov eax, cr0
    or eax, CR0_PAGING                 ; From here on it is 64-bit mode, but this code segment is still 32-bit.
    mov cr0, eax
    lgdt [boot_gdtr]
    jmp KERNEL_CODE:start_64

; Displays why it stops, in the text memory of the screen.
no_long_mode:
    mov esi, no_long_mode_text
    mov edi, 0xB8000
    mov ah, 0x4F                       ; White on red.
.Next:
    lodsb
    test al, al
    jz .Halt
    stosw
    jmp .Next
.Halt:
    cli
    hlt
    jmp .Halt

no_long_mode_text:
    db " TediOS needs a 64-bit processor, and this PC does not have one. ", 0

ALIGN 8
global boot_level4                     ; For Efi.cpp.
boot_gdt:
    dq 0
    dq 0x00AF9A000000FFFF              ; KERNEL_CODE
    dq 0x00CF92000000FFFF              ; KERNEL_DATA
boot_gdtr:
    dw boot_gdtr - boot_gdt - 1
    dd boot_gdt

;--------------------------------------------------------------------------------------------------------------

[BITS 64]
DEFAULT REL
start_64:
    mov ax, KERNEL_DATA
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, sys_stack+STACKSIZE       ; Writing the lower half of a register clears the upper half.

    extern main
    mov edi, ebp                       ; The parameters of C are in RDI, RSI, RDX, RCX, R8 and R9.
    mov esi, esi
    xor ebp, ebp                       ; The end of the list of callers on a blue screen.
    call main
    jmp $

;--------------------------------------------------------------------------------------------------------------

; extern "C" void GDT_Flush()
; Loads the GDT in 'gp' and the segment registers. CS can only be changed by a jump or return to another segment.
global GDT_Flush
extern gp
GDT_Flush:
    lgdt [gp]
    mov ax, KERNEL_DATA
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    pop rax                            ; The return address.
    push KERNEL_CODE
    push rax
    retfq

;--------------------------------------------------------------------------------------------------------------

; extern "C" void TSS_Flush(uint uSelector)
; Loads the task register with the TSS of this CPU, see FIRST_TSS_SELECTOR in "GDT.H".
global TSS_Flush
TSS_Flush:
    ltr di
    ret

;--------------------------------------------------------------------------------------------------------------

; extern "C" void StartUserMode(uintptr_t uEntryAddress, uintptr_t uStackAddress, uintptr_t uArgument, uintptr_t uFlags)
; Drops the current thread to ring 3 at the start of its process. Does not return: the thread only comes back into the
; kernel through interrupts and system calls, on the kernel stack that GDT_SetKernelStack() got for it. The argument is in
; rdi, like the first parameter of a C function. uFlags is for rflags, next to those that every process starts with.
global StartUserMode
StartUserMode:
    cli                                ; iretq enables them again.
    mov ax, USER_DATA
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push USER_DATA                     ; ss
    push rsi                           ; rsp
    or rcx, 0x202                      ; rflags: interrupts enabled, I/O privilege level 0.
    push rcx
    push USER_CODE                     ; cs
    push rdi                           ; rip
    mov rdi, rdx

    xor eax, eax                       ; Do not hand kernel values to the process.
    xor ebx, ebx
    xor ecx, ecx
    xor edx, edx
    xor esi, esi
    xor ebp, ebp
    xor r8d, r8d
    xor r9d, r9d
    xor r10d, r10d
    xor r11d, r11d
    xor r12d, r12d
    xor r13d, r13d
    xor r14d, r14d
    xor r15d, r15d
    iretq

;--------------------------------------------------------------------------------------------------------------

; extern "C" void SwitchTo(THREAD *pFrom, THREAD *pTo)
; Saves the registers of the current thread on its stack, and continues the other thread where it left off. uStack is
; the first member of THREAD. Interrupts must be off, the flags of each thread are part of what is saved. A function may
; change the registers that are not here, so the compiler does not expect them to stay.
; Scheduler::CreateThread() makes a stack like this for a new thread.
global SwitchTo
SwitchTo:
    push rbp
    push rbx
    push r12
    push r13
    push r14
    push r15
    pushfq
    mov [rdi], rsp
    mov rsp, [rsi]
    popfq
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rbp
    ret

;--------------------------------------------------------------------------------------------------------------

; extern "C" void IDT_Load()
; Loads the IDT in 'idtp' into the processor.
global IDT_Load
extern idtp
IDT_Load:
    lidt [idtp]
    ret

;--------------------------------------------------------------------------------------------------------------

; The registers on the stack, as in 'struct regs' in "System.h". The processor has already put the stack, the flags and
; the address of the code there, and the stubs below the error code and the number.
%macro PUSH_REGISTERS 0
    push rax
    push rcx
    push rdx
    push rbx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
%endmacro

%macro POP_REGISTERS 0
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    pop rdx
    pop rcx
    pop rax
%endmacro

; A stub for each exception (0 to 31), each interrupt of the PIC (32 to 47), and the vectors from 48 to 239: those of the I/O
; APIC (IRQ_IOAPIC_VECTOR in "IRQ.H"), and the others that nothing may use, so that one that arrives still gets its end of interrupt.
; They put their number on the stack, all of the rest is the same. The interrupt gates have already turned interrupts off.
%assign Number 0
%rep 240
    interrupt_%+Number:
    ; For these exceptions, the processor adds an error code by itself.
    %if !(Number = 8 || (Number >= 10 && Number <= 14) || Number = 17 || Number = 21 || Number = 29 || Number = 30)
        push 0
    %endif
        push Number
    %if Number < 32
        jmp exception_common
    %else
        jmp irq_common
    %endif
    %assign Number Number+1
%endrep

; extern "C" const uintptr_t InterruptStubs[240], for the IDT.
SECTION .rodata
global InterruptStubs
ALIGN 8
InterruptStubs:
%assign Number 0
%rep 240
    dq interrupt_%+Number
    %assign Number Number+1
%endrep
SECTION .text

; The interrupts of the local APIC, see "Smp.h".
%macro APIC_STUB 2
global %1
%1:
    push 0
    push %2
    jmp irq_common
%endmacro

APIC_STUB apic_timer,    0xF0
APIC_STUB apic_wake,     0xF1
APIC_STUB apic_stop,     0xF2
APIC_STUB apic_flush,    0xF3
APIC_STUB apic_alarm,    0xF5
APIC_STUB apic_spurious, 0xFF

;--------------------------------------------------------------------------------------------------------------

extern ISR_FaultHandler, IRQ_Handler, SysCall_Handler

exception_common:
    PUSH_REGISTERS
    cld                                ; C expects this, and a process can have changed it.
    mov rdi, rsp                       ; struct regs *
    call ISR_FaultHandler
    jmp interrupt_return

irq_common:
    PUSH_REGISTERS
    cld
    mov rdi, rsp
    call IRQ_Handler
    jmp interrupt_return

interrupt_return:
    POP_REGISTERS
    add rsp, 16                        ; The number and the error code.
    iretq

;--------------------------------------------------------------------------------------------------------------

; System calls, the instruction "syscall". EAX is the number, RSI/RDX/R10/R8/R9 are the parameters. The C handler stores the
; result in the rax of its 'struct regs'.
; The processor has put the address to return to in RCX and the flags in R11, and turned interrupts off (see
; SysCall_InstallCpu()). It is still on the stack of the process. SWAPGS makes GS point to the SYSCALLSTACK of this CPU,
; and back: only here, the rest of the kernel does not use GS.
global syscall_entry
syscall_entry:
    swapgs
    mov [gs:8], rsp
    mov rsp, [gs:0]
    push USER_DATA                     ; The same as an interrupt has, for 'struct regs'.
    push qword [gs:8]
    swapgs
    push r11
    push USER_CODE
    push rcx
    push 0
    push 0
    PUSH_REGISTERS
    sti                                ; A system call can wait, on the stack of its thread.
    mov rdi, rsp
    call SysCall_Handler

    ; Back with the quick way too. It takes the address from RCX and the flags from R11. From here on there can be no
    ; interrupt: at the end it would be on the stack of the process.
    cli
    POP_REGISTERS
    add rsp, 16
    test dword [rsp + 16], 0x100       ; The trap flag in rflags, see Debugging.h: sysret would make its exception before the next instruction, and not after it.
    jnz .Trap
    pop rcx                            ; rip
    add rsp, 8                         ; cs
    pop r11                            ; rflags
    pop rsp
    o64 sysret
.Trap:
    iretq

;--------------------------------------------------------------------------------------------------------------

SECTION .bss
ALIGN 4096
boot_level4:
    resb 4096
boot_level3:
    resb 4096
boot_level2:
    resb 4 * 4096
sys_stack:                             ; The stack of the boot thread. It grows down.
    resb STACKSIZE
