; The entry point of the kernel. The boot loader (Images/Source/Loader.asm) loads the kernel to 1 MB and jumps here,
; in 32-bit protected mode with interrupts off. EAX is BOOTINFO_MAGIC, and EBX the address of the BOOTINFO (BootInfo.h).
[BITS 32]
SECTION .text ; Must be explicit, or NASM 2.05 loses the global symbols in COFF output.
global start
start:
    jmp stublet

; The loader looks for this header in the first 64 bytes, at an address that is a multiple of 4. The linker script
; fills in the symbols.
ALIGN 4
    KERNEL_MAGIC equ 'KRNL'
    EXTERN __bss, __end
    dd KERNEL_MAGIC
    dd __end                           ; The end of the memory of the kernel. The loader puts files after it.

stublet:
    STACKSIZE equ 0x4000               ; 16 KB.

    ; The zeroed data (.bss) is not in the file, so it can contain anything. Both ends are at the start of a page.
    mov esi, eax
    mov edx, ebx
    mov edi, __bss
    mov ecx, __end
    sub ecx, edi
    shr ecx, 2
    xor eax, eax
    cld
    rep stosd

    mov esp, _sys_stack+STACKSIZE      ; In the zeroed data.
    push esi                           ; BOOTINFO_MAGIC.
    push edx                           ; The BOOTINFO.

    extern _main
    call _main
    jmp $

;--------------------------------------------------------------------------------------------------------------

; This will set up our new segment registers. We need to do
; something special in order to set CS. We do what is called a
; far jump. A jump that includes a segment as well as an offset.
; This is declared in C as 'extern void GDT_Flush();'
global _GDT_Flush
extern _gp
_GDT_Flush:
    lgdt [_gp]
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    jmp 0x08:flush2
flush2:
    ret

;--------------------------------------------------------------------------------------------------------------

; extern "C" void TSS_Flush(uint uSelector)
; Loads the task register with the TSS of this CPU, see FIRST_TSS_SELECTOR in "GDT.H".
global _TSS_Flush
_TSS_Flush:
    mov eax, [esp+4]
    ltr ax
    ret

;--------------------------------------------------------------------------------------------------------------

; extern "C" void StartUserMode(uint uEntryAddress, uint uStackAddress)
; Drops the current thread to ring 3 at the start of its program. Does not return: the thread only comes back into the
; kernel through interrupts and system calls, on the kernel stack that the scheduler put in the TSS for it.
global _StartUserMode
_StartUserMode:
    mov ecx, [esp+4]                   ; uEntryAddress
    mov edx, [esp+8]                   ; uStackAddress
    cli                                ; iret enables them again.

    mov ax, 0x23                       ; USER_DATA_SELECTOR
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push dword 0x23                    ; ss
    push edx                           ; esp
    push dword 0x202                   ; eflags: interrupts enabled, I/O privilege level 0.
    push dword 0x1B                    ; cs, USER_CODE_SELECTOR
    push ecx                           ; eip

    xor eax, eax                       ; Do not hand kernel values to the program.
    xor ebx, ebx
    xor ecx, ecx
    xor edx, edx
    xor esi, esi
    xor edi, edi
    xor ebp, ebp
    iret

;--------------------------------------------------------------------------------------------------------------

; extern "C" void SwitchTo(THREAD *pFrom, THREAD *pTo)
; Saves the registers of the current thread on its stack, and continues the other thread where it left off. uEsp is the
; first member of THREAD. Interrupts must be off, the flags of each thread are part of what is saved.
global _SwitchTo
_SwitchTo:
    mov eax, [esp+4]                   ; pFrom
    mov edx, [esp+8]                   ; pTo
    push ebp
    push ebx
    push esi
    push edi
    pushfd
    mov [eax], esp
    mov esp, [edx]
    popfd
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret

;--------------------------------------------------------------------------------------------------------------

; Loads the IDT defined in '_idtp' into the processor.
; This is declared in C as 'extern void IDT_Load();'
global _IDT_Load
extern _idtp
_IDT_Load:
    lidt [_idtp]
    ret

;--------------------------------------------------------------------------------------------------------------

; In just a few pages, we will add our Interrupt
; Service Routines (ISRs) right here!
global _isr0
global _isr1
global _isr2
global _isr3
global _isr4
global _isr5
global _isr6
global _isr7
global _isr8
global _isr9
global _isr10
global _isr11
global _isr12
global _isr13
global _isr14
global _isr15
global _isr16
global _isr17
global _isr18
global _isr19
global _isr20
global _isr21
global _isr22
global _isr23
global _isr24
global _isr25
global _isr26
global _isr27
global _isr28
global _isr29
global _isr30
global _isr31

;--------------------------------------------------------------------------------------------------------------

;  0: Divide By Zero Exception
_isr0:
    cli
    push byte 0
    push byte 0
    jmp isr_common_stub

;  1: Debug Exception
_isr1:
    cli
    push byte 0
    push byte 1
    jmp isr_common_stub

;  2: Non Maskable Interrupt Exception
_isr2:
    cli
    push byte 0
    push byte 2
    jmp isr_common_stub

;  3: Int 3 Exception
_isr3:
    cli
    push byte 0
    push byte 3
    jmp isr_common_stub

;  4: INTO Exception
_isr4:
    cli
    push byte 0
    push byte 4
    jmp isr_common_stub

;  5: Out of Bounds Exception
_isr5:
    cli
    push byte 0
    push byte 5
    jmp isr_common_stub

;  6: Invalid Opcode Exception
_isr6:
    cli
    push byte 0
    push byte 6
    jmp isr_common_stub

;  7: Coprocessor Not Available Exception
_isr7:
    cli
    push byte 0
    push byte 7
    jmp isr_common_stub

;  8: Double Fault Exception (With Error Code!)
_isr8:
    cli
    push byte 8
    jmp isr_common_stub

;  9: Coprocessor Segment Overrun Exception
_isr9:
    cli
    push byte 0
    push byte 9
    jmp isr_common_stub

; 10: Bad TSS Exception (With Error Code!)
_isr10:
    cli
    push byte 10
    jmp isr_common_stub

; 11: Segment Not Present Exception (With Error Code!)
_isr11:
    cli
    push byte 11
    jmp isr_common_stub

; 12: Stack Fault Exception (With Error Code!)
_isr12:
    cli
    push byte 12
    jmp isr_common_stub

; 13: General Protection Fault Exception (With Error Code!)
_isr13:
    cli
    push byte 13
    jmp isr_common_stub

; 14: Page Fault Exception (With Error Code!)
_isr14:
    cli
    push byte 14
    jmp isr_common_stub

; 15: Reserved Exception
_isr15:
    cli
    push byte 0
    push byte 15
    jmp isr_common_stub

; 16: Floating Point Exception
_isr16:
    cli
    push byte 0
    push byte 16
    jmp isr_common_stub

; 17: Alignment Check Exception
_isr17:
    cli
    push byte 0
    push byte 17
    jmp isr_common_stub

; 18: Machine Check Exception
_isr18:
    cli
    push byte 0
    push byte 18
    jmp isr_common_stub

; 19: Reserved
_isr19:
    cli
    push byte 0
    push byte 19
    jmp isr_common_stub

; 20: Reserved
_isr20:
    cli
    push byte 0
    push byte 20
    jmp isr_common_stub

; 21: Reserved
_isr21:
    cli
    push byte 0
    push byte 21
    jmp isr_common_stub

; 22: Reserved
_isr22:
    cli
    push byte 0
    push byte 22
    jmp isr_common_stub

; 23: Reserved
_isr23:
    cli
    push byte 0
    push byte 23
    jmp isr_common_stub

; 24: Reserved
_isr24:
    cli
    push byte 0
    push byte 24
    jmp isr_common_stub

; 25: Reserved
_isr25:
    cli
    push byte 0
    push byte 25
    jmp isr_common_stub

; 26: Reserved
_isr26:
    cli
    push byte 0
    push byte 26
    jmp isr_common_stub

; 27: Reserved
_isr27:
    cli
    push byte 0
    push byte 27
    jmp isr_common_stub

; 28: Reserved
_isr28:
    cli
    push byte 0
    push byte 28
    jmp isr_common_stub

; 29: Reserved
_isr29:
    cli
    push byte 0
    push byte 29
    jmp isr_common_stub

; 30: Reserved
_isr30:
    cli
    push byte 0
    push byte 30
    jmp isr_common_stub

; 31: Reserved
_isr31:
    cli
    push byte 0
    push byte 31
    jmp isr_common_stub

;--------------------------------------------------------------------------------------------------------------

; We call a C function in here. We need to let the assembler know
; that '_ISR_FaultHandler' exists in another file
extern  _ISR_FaultHandler

; This is our common ISR stub. It saves the processor state, sets
; up for kernel mode segments, calls the C-level fault handler,
; and finally restores the stack frame.
isr_common_stub:
    pusha
    push ds
    push es
    push fs
    push gs
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov eax, esp
    push eax
    mov eax, _ISR_FaultHandler
    call eax
    pop eax
    pop gs
    pop fs
    pop es
    pop ds
    popa
    add esp, 8
    iret

;--------------------------------------------------------------------------------------------------------------

global _irq0
global _irq1
global _irq2
global _irq3
global _irq4
global _irq5
global _irq6
global _irq7
global _irq8
global _irq9
global _irq10
global _irq11
global _irq12
global _irq13
global _irq14
global _irq15

; 32: IRQ0
_irq0:
    cli
    push byte 0
    push byte 32
    jmp irq_common_stub

; 33: IRQ1
_irq1:
    cli
    push byte 0
    push byte 33
    jmp irq_common_stub

; 34: IRQ2
_irq2:
    cli
    push byte 0
    push byte 34
    jmp irq_common_stub

; 35: IRQ3
_irq3:
    cli
    push byte 0
    push byte 35
    jmp irq_common_stub

; 36: IRQ4
_irq4:
    cli
    push byte 0
    push byte 36
    jmp irq_common_stub

; 37: IRQ5
_irq5:
    cli
    push byte 0
    push byte 37
    jmp irq_common_stub

; 38: IRQ6
_irq6:
    cli
    push byte 0
    push byte 38
    jmp irq_common_stub

; 39: IRQ7
_irq7:
    cli
    push byte 0
    push byte 39
    jmp irq_common_stub

; 40: IRQ8
_irq8:
    cli
    push byte 0
    push byte 40
    jmp irq_common_stub

; 41: IRQ9
_irq9:
    cli
    push byte 0
    push byte 41
    jmp irq_common_stub

; 42: IRQ10
_irq10:
    cli
    push byte 0
    push byte 42
    jmp irq_common_stub

; 43: IRQ11
_irq11:
    cli
    push byte 0
    push byte 43
    jmp irq_common_stub

; 44: IRQ12
_irq12:
    cli
    push byte 0
    push byte 44
    jmp irq_common_stub

; 45: IRQ13
_irq13:
    cli
    push byte 0
    push byte 45
    jmp irq_common_stub

; 46: IRQ14
_irq14:
    cli
    push byte 0
    push byte 46
    jmp irq_common_stub

; 47: IRQ15
_irq15:
    cli
    push byte 0
    push byte 47
    jmp irq_common_stub

;--------------------------------------------------------------------------------------------------------------

; The interrupts of the local APIC, see "Smp.h". The vectors are above 127, so "push byte" would make them negative.
global _apic_timer
global _apic_wake
global _apic_stop
global _apic_flush
global _apic_spurious

_apic_timer:
    cli
    push byte 0
    push dword 0xF0
    jmp irq_common_stub

_apic_wake:
    cli
    push byte 0
    push dword 0xF1
    jmp irq_common_stub

_apic_stop:
    cli
    push byte 0
    push dword 0xF2
    jmp irq_common_stub

_apic_flush:
    cli
    push byte 0
    push dword 0xF3
    jmp irq_common_stub

_apic_spurious:
    cli
    push byte 0
    push dword 0xFF
    jmp irq_common_stub

;--------------------------------------------------------------------------------------------------------------

extern _IRQ_Handler

irq_common_stub:
    pusha
    push ds
    push es
    push fs
    push gs

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov eax, esp

    push eax
    mov eax, _IRQ_Handler
    call eax
    pop eax

    pop gs
    pop fs
    pop es
    pop ds
    popa
    add esp, 8
    iret

;--------------------------------------------------------------------------------------------------------------

; System calls, "int 0x80". EAX is the number, EBX/ECX/EDX/ESI/EDI are the parameters.
; The stack frame matches 'struct regs', the C handler stores the result in its eax.
; This is installed as a trap gate, so interrupts stay enabled.
global _syscall_entry
extern _SysCall_Handler
_syscall_entry:
    push dword 0
    push dword 0x80
    pusha
    push ds
    push es
    push fs
    push gs
    mov dx, 0x10
    mov ds, dx
    mov es, dx
    mov fs, dx
    mov gs, dx
    cld
    mov eax, esp
    push eax
    call _SysCall_Handler
    pop eax
    pop gs
    pop fs
    pop es
    pop ds
    popa
    add esp, 8
    iret

;--------------------------------------------------------------------------------------------------------------

; Here is the definition of our BSS section. Right now, we'll use
; it just to store the stack. Remember that a stack actually grows
; downwards, so we declare the size of the data before declaring
; the identifier '_sys_stack'
SECTION .bss
align 32
_sys_stack:
   resb STACKSIZE                     ; reserve 16k stack on a quadword boundary

;--------------------------------------------------------------------------------------------------------------
