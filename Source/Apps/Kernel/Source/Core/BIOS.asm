; ============================================================
; File: BIOS.asm
;
; Purpose: Calls the BIOS: the video BIOS (int 0x10) and the disk functions (int 0x13).
;
; The BIOS is 16-bit code that only works in real mode, so this leaves protected mode, makes the call, and comes back.
;	In real mode only the first megabyte can be reached, so "BIOS.cpp" copies this code to BIOS_CODE_ADDRESS first.
;	Everything here must therefore be addressed with LOW(), not with the address that the linker gives it.
;	"BIOS.cpp" also writes the number of the interrupt into the copy, at _BIOSInterrupt.
; ============================================================

; These must match "BIOS.cpp".
BIOS_CODE_ADDRESS	EQU 0x7000	; The stack of the BIOS is below it.
BIOS_REGS_ADDRESS	EQU 0x7800	; BIOSREGS.

%define LOW(Label) (BIOS_CODE_ADDRESS + (Label - _BIOSCode))

; Selectors in the GDT below. The first two are the same as in the GDT of the kernel.
CODE_32		EQU 0x08
DATA_32		EQU 0x10
CODE_16		EQU 0x18
DATA_16		EQU 0x20

SECTION .text

global _BIOSCode, _BIOSCodeEnd, _BIOSInterrupt

; extern "C" void BIOSCode(void)
[BITS 32]
_BIOSCode:
	pushfd
	pushad
	cli
	mov [LOW(saved_esp)], esp
	sgdt [LOW(saved_gdt)]
	sidt [LOW(saved_idt)]

	mov eax, cr0
	mov [LOW(saved_cr0)], eax
	and eax, 0x7FFFFFFF				; Paging off. This code is at the same address with and without it.
	mov cr0, eax
	jmp short .NoPaging
.NoPaging:

	lgdt [LOW(bios_gdtr)]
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
_BIOSInterrupt:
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
	mov esp, [LOW(saved_esp)]

	mov eax, [LOW(saved_cr0)]
	mov cr0, eax
	jmp short .Paging
.Paging:
	lgdt [LOW(saved_gdt)]
	lidt [LOW(saved_idt)]
	popad
	popfd							; Enables interrupts again, if they were.
	ret

; ============================================================

ALIGN 8
bios_gdt:
	dq 0
	dq 0x00CF9A000000FFFF			; CODE_32
	dq 0x00CF92000000FFFF			; DATA_32
	dq 0x00009A000000FFFF			; CODE_16
	dq 0x000092000000FFFF			; DATA_16
bios_gdtr:
	dw bios_gdtr - bios_gdt - 1
	dd LOW(bios_gdt)

real_idt:							; The interrupt table of real mode is at address 0.
	dw 0x3FF
	dd 0

ALIGN 4
saved_esp	dd 0
saved_cr0	dd 0
saved_gdt	dw 0, 0, 0
saved_idt	dw 0, 0, 0

_BIOSCodeEnd:
