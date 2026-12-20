; ============================================================
; File: BIOS.asm
;
; Purpose: Calls the BIOS: the video BIOS (int 0x10) and the disk functions (int 0x13).
;
; The BIOS is 16-bit code that only works in real mode, so this leaves 64-bit mode, makes the call, and comes back. That
;	takes steps: 64-bit code, 32-bit code, paging off (which ends 64-bit mode), 16-bit code, real mode. And back.
;	In real mode only the first megabyte can be reached, so "BIOS.cpp" copies this code to BIOS_CODE_ADDRESS first.
;	Everything here must therefore be addressed with LOW(), not with the address that the linker gives it.
;	"BIOS.cpp" also writes the number of the interrupt into the copy, at BIOSInterrupt.
; ============================================================

; These must match "BIOS.cpp".
BIOS_CODE_ADDRESS	EQU 0x7000	; The stack of the BIOS is below it.
BIOS_REGS_ADDRESS	EQU 0x7800	; BIOSREGS.

%define LOW(Label) (BIOS_CODE_ADDRESS + (Label - BIOSCode))

; Selectors in the GDT below. The first two are the same as in the GDT of the kernel.
CODE_64		EQU 0x08
DATA_32		EQU 0x10
CODE_32		EQU 0x18
CODE_16		EQU 0x20
DATA_16		EQU 0x28

MSR_EFER	EQU 0xC0000080
LONG_MODE	EQU 0x100				; In EFER: paging turns 64-bit mode on.
LONG_ACTIVE	EQU 0x400				; In EFER, set by the processor.
CR4_PAE		EQU 0x20

SECTION .text

global BIOSCode, BIOSCodeEnd, BIOSInterrupt, BIOSKernelSpace

; extern "C" void BIOSCode(void)
[BITS 64]
BIOSCode:
	push rbx						; The registers that a function must keep.
	push rbp
	push r12
	push r13
	push r14
	push r15
	pushfq
	cli
	mov [abs LOW(saved_rsp)], rsp
	; The page tables of a program can be above 4 GB, where 32-bit code can not turn paging on again. Those of the kernel are
	; below it, and have everything that is needed here.
	mov rax, cr3
	mov [abs LOW(saved_space)], rax
	mov rax, [abs LOW(BIOSKernelSpace)]
	mov cr3, rax
	sgdt [abs LOW(saved_gdt)]
	sidt [abs LOW(saved_idt)]
	lgdt [abs LOW(bios_gdtr)]
	push CODE_32
	push LOW(compatible_32)
	retfq							; A far jump, which 64-bit code does not have.

[BITS 32]
compatible_32:
	mov ax, DATA_32
	mov ds, ax
	mov es, ax
	mov ss, ax
	mov eax, cr3
	mov [LOW(saved_cr3)], eax		; Those of the kernel.
	mov eax, cr0
	mov [LOW(saved_cr0)], eax
	and eax, 0x7FFFFFFF				; Paging off. This code is at the same address with and without it.
	mov cr0, eax
	jmp short .NoPaging
.NoPaging:

	; As the BIOS had them: if it turns paging on for itself, it must not get 64-bit mode.
	mov ecx, MSR_EFER
	rdmsr
	and eax, ~(LONG_MODE | LONG_ACTIVE)
	wrmsr
	mov eax, cr4
	mov [LOW(saved_cr4)], eax
	and eax, ~CR4_PAE
	mov cr4, eax
	jmp CODE_16:LOW(protected_16)

[BITS 16]
protected_16:
	mov ax, DATA_16					; Gives all segments the 64 KB limit of real mode.
	mov ds, ax
	mov es, ax
	mov fs, ax
	mov gs, ax
	mov ss, ax
	lidt [LOW(real_idt)]

	mov eax, cr0
	and al, 0xFE
	mov cr0, eax
	jmp 0x0000:LOW(real_mode)

real_mode:
	xor ax, ax
	mov ds, ax
	mov fs, ax
	mov gs, ax
	mov ss, ax
	mov sp, BIOS_CODE_ADDRESS

	mov ax, [BIOS_REGS_ADDRESS + 28]
	mov es, ax
	mov eax, [BIOS_REGS_ADDRESS + 0]
	mov ebx, [BIOS_REGS_ADDRESS + 4]
	mov ecx, [BIOS_REGS_ADDRESS + 8]
	mov edx, [BIOS_REGS_ADDRESS + 12]
	mov esi, [BIOS_REGS_ADDRESS + 16]
	mov edi, [BIOS_REGS_ADDRESS + 20]
	xor ebp, ebp

	db 0xCD							; INT, with the number that "BIOS.cpp" puts here.
BIOSInterrupt:
	db 0x10

	cli
	cld
	mov [ss:BIOS_REGS_ADDRESS + 0], eax
	pushf							; The carry flag says if a disk function failed.
	pop ax
	mov [ss:BIOS_REGS_ADDRESS + 30], ax
	mov [ss:BIOS_REGS_ADDRESS + 4], ebx
	mov [ss:BIOS_REGS_ADDRESS + 8], ecx
	mov [ss:BIOS_REGS_ADDRESS + 12], edx
	mov [ss:BIOS_REGS_ADDRESS + 16], esi
	mov [ss:BIOS_REGS_ADDRESS + 20], edi
	mov [ss:BIOS_REGS_ADDRESS + 24], ebp
	mov [ss:BIOS_REGS_ADDRESS + 28], es

	xor ax, ax
	mov ds, ax
	lgdt [LOW(bios_gdtr)]			; The BIOS could have loaded its own.
	mov eax, cr0
	or al, 1
	mov cr0, eax
	jmp dword CODE_32:LOW(protected_32)

[BITS 32]
protected_32:
	mov ax, DATA_32
	mov ds, ax
	mov es, ax
	mov fs, ax
	mov gs, ax
	mov ss, ax

	mov eax, [LOW(saved_cr4)]
	mov cr4, eax
	mov eax, [LOW(saved_cr3)]
	mov cr3, eax
	mov ecx, MSR_EFER
	rdmsr
	or eax, LONG_MODE
	wrmsr
	mov eax, [LOW(saved_cr0)]
	mov cr0, eax
	jmp CODE_64:LOW(long_64)

[BITS 64]
long_64:
	lgdt [abs LOW(saved_gdt)]
	lidt [abs LOW(saved_idt)]
	mov rax, [abs LOW(saved_space)]
	mov cr3, rax
	mov rsp, [abs LOW(saved_rsp)]
	popfq							; Enables interrupts again, if they were.
	pop r15
	pop r14
	pop r13
	pop r12
	pop rbp
	pop rbx
	ret

; ============================================================

ALIGN 8
bios_gdt:
	dq 0
	dq 0x00AF9A000000FFFF			; CODE_64
	dq 0x00CF92000000FFFF			; DATA_32
	dq 0x00CF9A000000FFFF			; CODE_32
	dq 0x00009A000000FFFF			; CODE_16
	dq 0x000092000000FFFF			; DATA_16
bios_gdtr:
	dw bios_gdtr - bios_gdt - 1
	dq LOW(bios_gdt)				; 64-bit code reads 8 bytes, the others 4.

real_idt:							; The interrupt table of real mode is at address 0.
	dw 0x3FF
	dd 0

ALIGN 8
saved_rsp	dq 0
saved_space	dq 0					; CR3 of the program or the kernel that calls the BIOS.
BIOSKernelSpace	dq 0				; "BIOS.cpp" puts it here.
saved_cr0	dd 0
saved_cr3	dd 0
saved_cr4	dd 0
saved_gdt	dw 0, 0, 0, 0, 0
saved_idt	dw 0, 0, 0, 0, 0

BIOSCodeEnd:
