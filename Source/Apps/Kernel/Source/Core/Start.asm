; The entry point of the kernel. The boot loader (Images/Source/Loader.asm) loads the kernel to 1 MB and jumps here,
; in 32-bit protected mode with interrupts off. EAX is BOOTINFO_MAGIC, and EBX the address of the BOOTINFO (BootInfo.h).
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
    dd _end                           ; The end of the memory of the kernel. The loader puts files after it.

stublet:
    STACKSIZE equ 0x4000               ; 16 KB.

    ; The zeroed data (.bss) is not in the file, so it can contain anything. Both ends are at the start of a page.
    mov esi, eax
    mov edx, ebx
    mov edi, _bss
    mov ecx, _end
    sub ecx, edi
    shr ecx, 2
    xor eax, eax
    cld
    rep stosd

    mov esp, sys_stack+STACKSIZE      ; In the zeroed data.
    push esi                           ; BOOTINFO_MAGIC.
    push edx                           ; The BOOTINFO.

    extern main
    call main
    jmp $

;--------------------------------------------------------------------------------------------------------------

; This will set up our new segment registers. We need to do
; something special in order to set CS. We do what is called a
; far jump. A jump that includes a segment as well as an offset.
; This is declared in C as 'extern void GDT_Flush();'
global GDT_Flush
extern gp
GDT_Flush:
    lgdt [gp]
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
global TSS_Flush
TSS_Flush:
    mov eax, [esp+4]
    ltr ax
    ret

;--------------------------------------------------------------------------------------------------------------

; extern "C" void StartUserMode(uint uEntryAddress, uint uStackAddress)
; Drops the current thread to ring 3 at the start of its program. Does not return: the thread only comes back into the
; kernel through interrupts and system calls, on the kernel stack that the scheduler put in the TSS for it.
global StartUserMode
StartUserMode:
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
global SwitchTo
SwitchTo:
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

; Loads the IDT defined in 'idtp' into the processor.
; This is declared in C as 'extern void IDT_Load();'
global IDT_Load
extern idtp
IDT_Load:
    lidt [idtp]
    ret

;--------------------------------------------------------------------------------------------------------------

; In just a few pages, we will add our Interrupt
; Service Routines (ISRs) right here!
global isr0
global isr1
global isr2
global isr3
global isr4
global isr5
global isr6
global isr7
global isr8
global isr9
global isr10
global isr11
global isr12
global isr13
global isr14
global isr15
global isr16
global isr17
global isr18
global isr19
global isr20
global isr21
global isr22
global isr23
global isr24
global isr25
global isr26
global isr27
global isr28
global isr29
global isr30
global isr31

;--------------------------------------------------------------------------------------------------------------

;  0: Divide By Zero Exception
isr0:
    cli
    push byte 0
    push byte 0
    jmp isr_common_stub

;  1: Debug Exception
isr1:
    cli
    push byte 0
    push byte 1
    jmp isr_common_stub

;  2: Non Maskable Interrupt Exception
isr2:
    cli
    push byte 0
    push byte 2
    jmp isr_common_stub

;  3: Int 3 Exception
isr3:
    cli
    push byte 0
    push byte 3
    jmp isr_common_stub

;  4: INTO Exception
isr4:
    cli
    push byte 0
    push byte 4
    jmp isr_common_stub

;  5: Out of Bounds Exception
isr5:
    cli
    push byte 0
    push byte 5
    jmp isr_common_stub

;  6: Invalid Opcode Exception
isr6:
    cli
    push byte 0
    push byte 6
    jmp isr_common_stub

;  7: Coprocessor Not Available Exception
isr7:
    cli
    push byte 0
    push byte 7
    jmp isr_common_stub

;  8: Double Fault Exception (With Error Code!)
isr8:
    cli
    push byte 8
    jmp isr_common_stub

;  9: Coprocessor Segment Overrun Exception
isr9:
    cli
    push byte 0
    push byte 9
    jmp isr_common_stub

; 10: Bad TSS Exception (With Error Code!)
isr10:
    cli
    push byte 10
    jmp isr_common_stub

; 11: Segment Not Present Exception (With Error Code!)
isr11:
    cli
    push byte 11
    jmp isr_common_stub

; 12: Stack Fault Exception (With Error Code!)
isr12:
    cli
    push byte 12
    jmp isr_common_stub

; 13: General Protection Fault Exception (With Error Code!)
isr13:
    cli
    push byte 13
    jmp isr_common_stub

; 14: Page Fault Exception (With Error Code!)
isr14:
    cli
    push byte 14
    jmp isr_common_stub

; 15: Reserved Exception
isr15:
    cli
    push byte 0
    push byte 15
    jmp isr_common_stub

; 16: Floating Point Exception
isr16:
    cli
    push byte 0
    push byte 16
    jmp isr_common_stub

; 17: Alignment Check Exception
isr17:
    cli
    push byte 0
    push byte 17
    jmp isr_common_stub

; 18: Machine Check Exception
isr18:
    cli
    push byte 0
    push byte 18
    jmp isr_common_stub

; 19: Reserved
isr19:
    cli
    push byte 0
    push byte 19
    jmp isr_common_stub

; 20: Reserved
isr20:
    cli
    push byte 0
    push byte 20
    jmp isr_common_stub

; 21: Reserved
isr21:
    cli
    push byte 0
    push byte 21
    jmp isr_common_stub

; 22: Reserved
isr22:
    cli
    push byte 0
    push byte 22
    jmp isr_common_stub

; 23: Reserved
isr23:
    cli
    push byte 0
    push byte 23
    jmp isr_common_stub

; 24: Reserved
isr24:
    cli
    push byte 0
    push byte 24
    jmp isr_common_stub

; 25: Reserved
isr25:
    cli
    push byte 0
    push byte 25
    jmp isr_common_stub

; 26: Reserved
isr26:
    cli
    push byte 0
    push byte 26
    jmp isr_common_stub

; 27: Reserved
isr27:
    cli
    push byte 0
    push byte 27
    jmp isr_common_stub

; 28: Reserved
isr28:
    cli
    push byte 0
    push byte 28
    jmp isr_common_stub

; 29: Reserved
isr29:
    cli
    push byte 0
    push byte 29
    jmp isr_common_stub

; 30: Reserved
isr30:
    cli
    push byte 0
    push byte 30
    jmp isr_common_stub

; 31: Reserved
isr31:
    cli
    push byte 0
    push byte 31
    jmp isr_common_stub

;--------------------------------------------------------------------------------------------------------------

; We call a C function in here. We need to let the assembler know
; that 'ISR_FaultHandler' exists in another file
extern  ISR_FaultHandler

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
    mov eax, ISR_FaultHandler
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

global irq0
global irq1
global irq2
global irq3
global irq4
global irq5
global irq6
global irq7
global irq8
global irq9
global irq10
global irq11
global irq12
global irq13
global irq14
global irq15

; 32: IRQ0
irq0:
    cli
    push byte 0
    push byte 32
    jmp irq_common_stub

; 33: IRQ1
irq1:
    cli
    push byte 0
    push byte 33
    jmp irq_common_stub

; 34: IRQ2
irq2:
    cli
    push byte 0
    push byte 34
    jmp irq_common_stub

; 35: IRQ3
irq3:
    cli
    push byte 0
    push byte 35
    jmp irq_common_stub

; 36: IRQ4
irq4:
    cli
    push byte 0
    push byte 36
    jmp irq_common_stub

; 37: IRQ5
irq5:
    cli
    push byte 0
    push byte 37
    jmp irq_common_stub

; 38: IRQ6
irq6:
    cli
    push byte 0
    push byte 38
    jmp irq_common_stub

; 39: IRQ7
irq7:
    cli
    push byte 0
    push byte 39
    jmp irq_common_stub

; 40: IRQ8
irq8:
    cli
    push byte 0
    push byte 40
    jmp irq_common_stub

; 41: IRQ9
irq9:
    cli
    push byte 0
    push byte 41
    jmp irq_common_stub

; 42: IRQ10
irq10:
    cli
    push byte 0
    push byte 42
    jmp irq_common_stub

; 43: IRQ11
irq11:
    cli
    push byte 0
    push byte 43
    jmp irq_common_stub

; 44: IRQ12
irq12:
    cli
    push byte 0
    push byte 44
    jmp irq_common_stub

; 45: IRQ13
irq13:
    cli
    push byte 0
    push byte 45
    jmp irq_common_stub

; 46: IRQ14
irq14:
    cli
    push byte 0
    push byte 46
    jmp irq_common_stub

; 47: IRQ15
irq15:
    cli
    push byte 0
    push byte 47
    jmp irq_common_stub

;--------------------------------------------------------------------------------------------------------------

; The interrupts of the local APIC, see "Smp.h". The vectors are above 127, so "push byte" would make them negative.
global apic_timer
global apic_wake
global apic_stop
global apic_flush
global apic_spurious

apic_timer:
    cli
    push byte 0
    push dword 0xF0
    jmp irq_common_stub

apic_wake:
    cli
    push byte 0
    push dword 0xF1
    jmp irq_common_stub

apic_stop:
    cli
    push byte 0
    push dword 0xF2
    jmp irq_common_stub

apic_flush:
    cli
    push byte 0
    push dword 0xF3
    jmp irq_common_stub

apic_spurious:
    cli
    push byte 0
    push dword 0xFF
    jmp irq_common_stub

;--------------------------------------------------------------------------------------------------------------

extern IRQ_Handler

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
    mov eax, IRQ_Handler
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
global syscall_entry
extern SysCall_Handler
syscall_entry:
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
    call SysCall_Handler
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
; the identifier 'sys_stack'
SECTION .bss
align 32
sys_stack:
   resb STACKSIZE                     ; reserve 16k stack on a quadword boundary

;--------------------------------------------------------------------------------------------------------------
