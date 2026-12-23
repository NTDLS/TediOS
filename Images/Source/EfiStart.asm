; ============================================================
; File: EfiStart.asm
;
; Purpose: The first and the last part of the boot loader for UEFI, BOOTX64.EFI. The rest is EfiLoader.cpp.
;
; The firmware only starts files in the format of Windows (PE32+). The linker can not make those, so the header is written
;	here, and EfiLoader.ld puts everything else behind it, exactly as it will be in memory. The code works at any address.
;
; Designed for use with NASM, as an ELF64 object. EfiLoader.ld links it at 0, so the address of a symbol is its place in the file.
; ============================================================

[BITS 64]
DEFAULT REL

EXTERN _text, _text_size, _data, _data_size, _reloc, _image_size

BOOTINFO_MAGIC		EQU 'BOOT'			; See BootInfo.h.
CODE32_SELECTOR		EQU 0x08			; The same as in Loader.asm.
DATA_SELECTOR		EQU 0x10

; EFIHANDOVER in EfiLoader.cpp.
HANDOVER_INFO		EQU 0				; Where the BOOTINFO is now, where it goes, and its size in units of 4 bytes.
HANDOVER_INFO_TO	EQU 4
HANDOVER_INFO_SIZE	EQU 8
HANDOVER_KERNEL		EQU 12				; The same for the kernel, with the files after it.
HANDOVER_KERNEL_TO	EQU 16
HANDOVER_KERNEL_SIZE EQU 20

MSR_EFER			EQU 0xC0000080

SECTION .header
	DB 'MZ'
	TIMES 58 DB 0
	DD PeHeader

PeHeader:
	DB 'PE', 0, 0
	DW 0x8664							; For x86-64 processors.
	DW 3								; Sections.
	DD 0, 0, 0
	DW SectionTable - OptionalHeader
	DW 0x022E							; An executable without line numbers, symbols and debug data, that can be above 2 GB.

OptionalHeader:
	DW 0x020B							; PE32+
	DB 1, 0
	DD _text_size
	DD _data_size
	DD 0
	DD EfiStart
	DD _text
	DQ 0								; No address that it would like to have.
	DD 0x1000							; Alignment of the sections in memory, and in the file.
	DD 0x1000
	DW 0, 0
	DW 0, 0
	DW 0, 0
	DD 0
	DD _image_size
	DD 0x1000							; Of the headers.
	DD 0
	DW 10								; An application for UEFI.
	DW 0x0100							; It works when only .text can be executed.
	DQ 0, 0, 0, 0
	DD 0
	DD 16								; Directories. Only the one for relocations is there.
	DQ 0, 0, 0, 0, 0
	DD _reloc, 12
	TIMES 10 DQ 0

SectionTable:
	DB '.text', 0, 0, 0
	DD _text_size, _text, _text_size, _text
	DD 0, 0, 0
	DD 0x60000020						; Code, that can be executed and read.
	DB '.data', 0, 0, 0
	DD _data_size, _data, _data_size, _data
	DD 0, 0, 0
	DD 0xC0000040						; Data, that can be read and written.
	DB '.reloc', 0, 0
	DD 0x1000, _reloc, 0x1000, _reloc
	DD 0, 0, 0
	DD 0x42000040

; Nothing has to be changed for the address where the firmware puts this, but some want to see a list of such places.
SECTION .reloc
	DD 0, 12
	DW 0, 0

; ============================================================

SECTION .text

; The firmware starts this, with the image in RCX and the system table in RDX, and a stack that is aligned like for a function of C.
GLOBAL EfiStart
EXTERN LoaderMain
EfiStart:
	SUB RSP, 40
	PUSH RDI							; UEFI wants these back, and C may change them.
	PUSH RSI
	MOV RDI, RCX
	MOV RSI, RDX
	CALL LoaderMain
	POP RSI
	POP RDI
	ADD RSP, 40
	RET

; ============================================================
; EfiLoader.cpp copies the code from here to memory below 4 GB that nothing is copied over, and jumps there when the firmware has let go of
; the PC. RDI has the address of the EFIHANDOVER, and RSI that of the end of a small stack.
;
; It leaves 64-bit mode, copies the kernel to its place, and starts it exactly like Loader.asm does. That way it does not matter what the
; firmware has turned on, like a fifth level of page tables, and Start.asm has only one way in.

GLOBAL Handover, HandoverEnd
Handover:
	CLI
	CLD
	MOV RSP, RSI
	LEA RAX, [Gdt]
	MOV [GdtPointer + 2], RAX
	LGDT [GdtPointer]
	MOV RAX, CR4
	AND EAX, ~((1 << 17) | (1 << 23))	; Paging can not be turned off with these: PCIDE and CET.
	MOV CR4, RAX
	LEA RAX, [.Compatible]
	PUSH CODE32_SELECTOR
	PUSH RAX
	RETFQ

[BITS 32]
.Compatible:
	MOV AX, DATA_SELECTOR
	MOV DS, AX
	MOV ES, AX
	MOV FS, AX
	MOV GS, AX
	MOV SS, AX
	MOV ESP, ESI

	MOV EAX, CR0
	AND EAX, 0x7FFFFFFF					; Paging, and with it 64-bit mode.
	MOV CR0, EAX
	MOV ECX, MSR_EFER
	XOR EAX, EAX
	XOR EDX, EDX
	WRMSR
	MOV CR4, EAX
	MOV CR3, EAX

	MOV EBP, EDI
	MOV ESI, [EBP + HANDOVER_KERNEL]
	MOV EDI, [EBP + HANDOVER_KERNEL_TO]
	MOV ECX, [EBP + HANDOVER_KERNEL_SIZE]
	REP MOVSD
	MOV ESI, [EBP + HANDOVER_INFO]
	MOV EDI, [EBP + HANDOVER_INFO_TO]
	MOV ECX, [EBP + HANDOVER_INFO_SIZE]
	REP MOVSD

	MOV EAX, BOOTINFO_MAGIC
	MOV EBX, [EBP + HANDOVER_INFO_TO]
	JMP [EBP + HANDOVER_KERNEL_TO]
[BITS 64]

ALIGN 8
Gdt:
	DQ 0
	DQ 0x00CF9A000000FFFF				; CODE32_SELECTOR
	DQ 0x00CF92000000FFFF				; DATA_SELECTOR
GdtPointer:
	DW GdtPointer - Gdt - 1
	DQ 0
HandoverEnd:
