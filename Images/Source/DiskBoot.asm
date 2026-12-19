; ============================================================
; File: DiskBoot.asm
;
; Purpose: Starts TediOS from a hard disk or a USB stick.
;
; The BIOS loads only the first sector of the disk to 0x7C00 and starts it. It loads Loader.asm from the sectors that
;	follow to LOADER_ADDRESS, and starts it.
;	- On a hard disk, the first sector is also the superblock of the Simple File System, so the code must end before
;	  offset 404. "install" writes this file to the disk, see WriteBootCode() in SimpleFileSystem.cpp. It keeps the
;	  superblock, and the list of files in the loader stays empty.
;	- On a USB stick, ImageBuilder fills in the partition table, and the list of files in the loader.
;
; Designed for use with NASM, as a flat binary of 64 sectors: the space that the Simple File System reserves.
; Build.bat assembles Loader.asm to Loader.bin first.
; ============================================================

[BITS 16]
[ORG 0x7C00]

SECTOR_SIZE		EQU 512
LOADER_ADDRESS	EQU 0x8000	; The same in Loader.asm.
LOADER_SECTORS	EQU 63
READ_TRIES		EQU 5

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

	; Sector numbers only work if the BIOS has the extended functions, so on every PC since about 1998.
	MOV AH, 0x41
	MOV BX, 0x55AA
	INT 0x13
	MOV SI, OldText
	JC PrintError
	CMP BX, 0xAA55
	JNE PrintError

	MOV BP, READ_TRIES

ReadAgain:
	MOV WORD [PacketCount], LOADER_SECTORS	; The BIOS can change this.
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

ErrorText	DB "The boot disk could not be read.", 0
OldText		DB "The BIOS is too old to start TediOS from this disk.", 0
BootDrive	DB 0

ALIGN 4
Packet:
	DB 16, 0
PacketCount:
	DW LOADER_SECTORS
	DW 0
PacketSegment:
	DW LOADER_ADDRESS / 16
PacketSector:
	DD 1, 0

; The superblock of the Simple File System starts here, then the partition table of a USB stick, and the signature.
	TIMES 404 - ($ - $$) DB 0
	TIMES 510 - ($ - $$) DB 0
	DW 0xAA55

; ============================================================

	INCBIN "Loader.bin"
	TIMES 64 * SECTOR_SIZE - ($ - $$) DB 0
