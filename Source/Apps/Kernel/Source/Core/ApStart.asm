; ============================================================
; File: ApStart.asm
;
; Purpose: Where the other CPUs start, see "Smp.cpp".
;
; A CPU that gets the STARTUP message begins in real mode at an address below 1 MB, so "Smp.cpp" copies this code to
;	AP_START_ADDRESS first and fills in ApStartData. Everything here must therefore be addressed with LOW(), not with
;	the address that the linker gives it. The code loads the GDT of the kernel, enables protected mode and paging the
;	way the first CPU has them, loads the IDT, and calls the C function in ApStartData on the stack in ApStartData.
; ============================================================

; This must match "Smp.cpp".
AP_START_ADDRESS	EQU 0x9000

%define LOW(Label) (AP_START_ADDRESS + (Label - _ApStartCode))

CODE_32		EQU 0x08	; KERNEL_CODE_SELECTOR in "GDT.H".
DATA_32		EQU 0x10	; KERNEL_DATA_SELECTOR.

SECTION .text

global _ApStartCode, _ApStartData, _ApStartCodeEnd

[BITS 16]
_ApStartCode:
	cli
	cld
	xor ax, ax
	mov ds, ax
	o32 lgdt [LOW(_ApStartData)]	; The GDT of the kernel, with its full 32-bit address.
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
	mov eax, [LOW(ap_cr0)]				; Paging on. This code is at the same address with and without it.
	mov cr0, eax
	jmp short .Paging
.Paging:
	lidt [LOW(ap_idtr)]
	mov esp, [LOW(ap_stack)]
	mov eax, [LOW(ap_entry)]
	call eax							; Does not return.
.Halt:
	cli
	hlt
	jmp short .Halt

; Filled in by "Smp.cpp", see APSTARTDATA there.
ALIGN 4
_ApStartData:
ap_gdtr		dw 0
			dd 0
ap_idtr		dw 0
			dd 0
ap_cr0		dd 0
ap_cr3		dd 0
ap_cr4		dd 0
ap_stack	dd 0
ap_entry	dd 0

_ApStartCodeEnd:
