; ============================================================
; File: CDBoot.asm
;
; Purpose: Starts TediOS from a CD.
;
; The BIOS loads only the first 2048 bytes of this file to 0x7C00 and starts them. They load the rest of the file, which
;	is Loader.asm, to LOADER_ADDRESS and start it. ImageBuilder fills in the boot information table, and the list of
;	files in the loader.
;
; Designed for use with NASM, as a flat binary. Build.bat assembles Loader.asm to Loader.bin first.
; ============================================================

[BITS 16]
[ORG 0x7C00]

CD_SECTOR_SIZE	EQU 2048
LOADER_ADDRESS	EQU 0x8000	; The same in Loader.asm.
READ_TRIES		EQU 5

	JMP SHORT Start
	TIMES 8 - ($ - $$) DB 0

; The standard "boot information table", at offset 8.
BootInfo:
	DD 0			; Sector of the volume descriptor.
FileSector:
	DD 0			; Sector where this file starts.
FileSize:
	DD 0			; Size of this file.
	DD 0			; Checksum of this file.
	TIMES 40 DB 0	; Reserved.

; ============================================================

Start:
	CLI
	JMP 0x0000:SetSegment	; Some BIOSes start at 0x07C0:0x0000.
SetSegment:
	XOR AX, AX
	MOV DS, AX
	MOV ES, AX
	MOV SS, AX
	MOV SP, 0x7C00
	STI
	CLD

	MOV [BootDrive], DL

	; The loader starts in the second sector of this file.
	MOV EAX, [FileSector]
	INC EAX
	MOV [PacketSector], EAX
	MOV EAX, [FileSize]
	ADD EAX, CD_SECTOR_SIZE - 1
	SHR EAX, 11
	DEC AX
	MOV CX, AX
	MOV SI, ErrorText
	JCXZ PrintError

ReadNext:
	PUSH CX
	MOV BP, READ_TRIES

ReadAgain:
	MOV WORD [PacketCount], 1	; The BIOS can change this.
	MOV SI, Packet
	MOV AH, 0x42				; Extended read.
	MOV DL, [BootDrive]
	INT 0x13
	JNC ReadDone

	XOR AH, AH					; Reset the drive, it can still be starting up.
	MOV DL, [BootDrive]
	INT 0x13
	DEC BP
	JNZ ReadAgain

	MOV SI, ErrorText
	JMP PrintError

ReadDone:
	ADD WORD [PacketSegment], CD_SECTOR_SIZE / 16
	INC DWORD [PacketSector]
	POP CX
	LOOP ReadNext

	MOV DL, [BootDrive]			; The loader needs to know where it was started from.
	JMP 0x0000:LOADER_ADDRESS

; ============================================================

PrintError:
	LODSB
	OR AL, AL
	JZ Halt
	MOV AH, 0x0E
	MOV BX, 0x0007
	INT 0x10
	JMP PrintError
Halt:
	HLT
	JMP Halt

; ============================================================

ErrorText	DB "The boot CD could not be read.", 0
BootDrive	DB 0

ALIGN 4
Packet:
	DB 16, 0
PacketCount:
	DW 1
	DW 0
PacketSegment:
	DW LOADER_ADDRESS / 16
PacketSector:
	DD 0, 0

; Everything above must end before LOADER_ADDRESS, or it would overwrite itself while loading.
	TIMES (LOADER_ADDRESS - 0x7C00) - ($ - $$) DB 0
	TIMES CD_SECTOR_SIZE - ($ - $$) DB 0

; ============================================================

	INCBIN "Loader.bin"
