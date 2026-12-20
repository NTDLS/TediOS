; ============================================================
; File: ApStart.asm
;
; Purpose: Where the other CPUs start, see "Smp.cpp".
;
; A CPU that gets the STARTUP message begins in real mode at an address below 1 MB, so "Smp.cpp" copies this code to
;	AP_START_ADDRESS first and fills in ApStartData. Everything here must therefore be addressed with LOW(), not with
;	the address that the linker gives it. The code goes to protected mode with a GDT of its own, then to 64-bit mode with
;	the page tables and settings of the first CPU. Then it loads the GDT and IDT of the kernel, and calls the C function in
;	ApStartData on the stack in ApStartData.
; ============================================================

; This must match "Smp.cpp".
AP_START_ADDRESS	EQU 0x9000

%define LOW(Label) (AP_START_ADDRESS + (Label - ApStartCode))

; Selectors in the GDT below. The first two are the same as in the GDT of the kernel.
CODE_64		EQU 0x08
DATA_32		EQU 0x10
CODE_32		EQU 0x18

MSR_EFER	EQU 0xC0000080

SECTION .text

global ApStartCode, ApStartData, ApStartCodeEnd

[BITS 16]
ApStartCode:
	cli
	cld
	xor ax, ax
	mov ds, ax
	lgdt [LOW(start_gdtr)]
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

	mov eax, [LOW(ap_cr4)]
	mov cr4, eax
	mov eax, [LOW(ap_cr3)]
	mov cr3, eax
	mov ecx, MSR_EFER
	mov eax, [LOW(ap_efer)]
	xor edx, edx
	wrmsr
	mov eax, [LOW(ap_cr0)]				; Paging on. This code is at the same address with and without it.
	mov cr0, eax
	jmp CODE_64:LOW(long_64)

[BITS 64]
long_64:
	lgdt [abs LOW(ap_gdtr)]
	lidt [abs LOW(ap_idtr)]
	mov rsp, [abs LOW(ap_stack)]
	xor ebp, ebp
	mov rax, [abs LOW(ap_entry)]
	call rax							; Does not return.
.Halt:
	cli
	hlt
	jmp short .Halt

ALIGN 8
start_gdt:
	dq 0
	dq 0x00AF9A000000FFFF			; CODE_64
	dq 0x00CF92000000FFFF			; DATA_32
	dq 0x00CF9A000000FFFF			; CODE_32
start_gdtr:
	dw start_gdtr - start_gdt - 1
	dd LOW(start_gdt)

; Filled in by "Smp.cpp", see APSTARTDATA there.
ALIGN 8
ApStartData:
ap_gdtr		dw 0
			dq 0
ap_idtr		dw 0
			dq 0
ap_cr0		dd 0
ap_cr3		dd 0
ap_cr4		dd 0
ap_efer		dd 0
ap_stack	dq 0
ap_entry	dq 0

ApStartCodeEnd:
