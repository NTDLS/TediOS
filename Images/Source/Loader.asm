; ============================================================
; File: Loader.asm
;
; Purpose: Loads the kernel and the files for disk X:, then starts the kernel.
;
; CDBoot.asm (from a CD) or DiskBoot.asm (from a hard disk or a USB stick) loads this to LOADER_ADDRESS and starts it,
;	with the number of the boot drive in DL. It then:
;	1. Turns on the memory above 1 MB (the A20 line), and asks the BIOS for the memory map.
;	2. Loads the kernel to 1 MB, and the files for disk X: after it, each at the start of a page.
;	3. Switches to 32-bit protected mode and jumps to the kernel, with EAX = BOOTINFO_MAGIC and EBX = the BOOTINFO.
;
; Where the files are:
;	- On a CD or a USB stick, in the list after the header. Tools\ImageBuilder fills it in, because it knows
;	  where it puts each file. Then the file system of the CD or the stick does not matter.
;	- On a hard disk, the list is empty. The disk has the Simple File System (see Documentation/Kernel/SFS-Format.md), and the
;	  files are \kernel.bin and those in SfsFiles: the shell and the library that it needs. Its first sector, DiskBoot.asm and
;	  the superblock, is still at 0x7C00.
;
; BIOS disk functions read the sectors to a buffer below 1 MB, and CopyHigh copies them to their place.
; The layout of BOOTINFO must stay the same as in Source/Apps/Kernel/Source/Core/BootInfo.h.
;
; Designed for use with NASM, as a flat binary.
; ============================================================

[BITS 16]
[ORG 0x8000]

LOADER_ADDRESS		EQU 0x8000		; The same in CDBoot.asm and DiskBoot.asm.
STACK_ADDRESS		EQU 0x7C00		; It grows down, below the boot sector.
KERNEL_ADDRESS		EQU 0x100000
KERNEL_MAGIC		EQU 'KRNL'		; In the header of the kernel, see Start.asm.
MEMORY_LIMIT		EQU 0x400000	; BASE_MEMORY_ADDRESS in MemoryManager.h, the kernel uses the memory from there up.
PAGE_SIZE			EQU 4096
READ_TRIES			EQU 5

CHUNK_SEGMENT		EQU 0x1000		; 0x10000: up to CHUNK_SIZE bytes that were read, before they are copied.
CHUNK_SIZE			EQU 32768
MAP_SEGMENT			EQU 0x1800		; 0x18000: one sector of the block map of SFS.

CODE_SELECTOR		EQU 0x08		; In Gdt below. The kernel has the same ones until it loads its own.
DATA_SELECTOR		EQU 0x10

; The list in the header.
MAX_FILES			EQU 256			; Including the kernel. The same in BootInfo.h.
LIST_ENTRY_SIZE		EQU 64
LIST_SECTOR			EQU 0			; Its first sector, in sectors of SectorSize bytes.
LIST_SIZE			EQU 4			; In bytes.
LIST_NAME			EQU 8			; Like "apps/shell.bxe", with a null.

; BOOTINFO, see BootInfo.h.
BOOTINFO_ADDRESS	EQU 0x1000
BOOTINFO_MAGIC		EQU 'BOOT'
BOOT_MAX_MEMORY		EQU 32
BOOT_MAX_FILES		EQU MAX_FILES - 1	; The kernel is not one of them.
BOOT_NAME_SIZE		EQU 56
INFO_MAGIC			EQU BOOTINFO_ADDRESS + 0
INFO_DRIVE			EQU BOOTINFO_ADDRESS + 4
INFO_LOWMEMORY		EQU BOOTINFO_ADDRESS + 8
INFO_MEMORYCOUNT	EQU BOOTINFO_ADDRESS + 12
INFO_FILECOUNT		EQU BOOTINFO_ADDRESS + 16
INFO_MEMORY			EQU BOOTINFO_ADDRESS + 32				; Entries of 24 bytes: base, length, type, attributes.
INFO_FILES			EQU INFO_MEMORY + BOOT_MAX_MEMORY * 24	; Entries of 64 bytes: address, size, name.
INFO_SIZE			EQU INFO_FILES + BOOT_MAX_FILES * 64 - BOOTINFO_ADDRESS

; The superblock of SFS, see SUPERBLOCK in SimpleFileSystem.h.
SB					EQU 0x7C00
SB_ROOTBLOCK		EQU SB + 408
SB_MAGIC			EQU SB + 412
SB_VERSION			EQU SB + 414
SB_TOTALBLOCKS		EQU SB + 416
SB_STARTINGBLOCK	EQU SB + 420
SB_BLOCKSIZE		EQU SB + 424
SB_SECTORSPERBLOCK	EQU SB + 426
SB_SIGNATURE		EQU SB + 438
SFS_MAGIC			EQU 128
SFS_VERSION			EQU 3
MAP_PER_SECTOR		EQU 128			; Entries of 4 bytes in each sector of the block map.

; A directory entry of SFS, see INDEXENTRY in SimpleFileSystem.h.
ENTRY_SIZE			EQU 128
ENTRY_ATTRIBUTES	EQU 96
ENTRY_FIRSTBLOCK	EQU 100
ENTRY_BYTES			EQU 104		; 64 bits, the files that this loads fit in the first 32.
ATTRIBUTE_USED		EQU 0x0001

	JMP Main
	TIMES 4 - ($ - $$) DB 0

; ============================================================
; The header. Tools\ImageBuilder finds it by its "TLDR", and fills in the rest.

	DB 'TLDR'
SectorSize	DW 512		; Of the boot drive: 2048 on a CD.
FileCount	DW 0		; 0: find the files with the Simple File System.
FileList:				; MAX_FILES entries, see LIST_*. The first is the kernel.
	TIMES MAX_FILES * LIST_ENTRY_SIZE DB 0

; ============================================================

Main:
	CLI
	XOR AX, AX
	MOV DS, AX
	MOV ES, AX
	MOV SS, AX
	MOV SP, STACK_ADDRESS
	STI
	CLD

	MOV [BootDrive], DL
	MOV SI, StartText
	CALL Print

	CALL EnableA20

	MOV DI, BOOTINFO_ADDRESS
	MOV CX, INFO_SIZE / 2
	XOR AX, AX
	REP STOSW
	MOV DWORD [INFO_MAGIC], BOOTINFO_MAGIC
	MOVZX EAX, BYTE [BootDrive]
	MOV [INFO_DRIVE], EAX
	CALL GetMemory

	CMP WORD [FileCount], 0
	JE LoadFromSfs

; ============================================================
; From a CD or a USB stick: the files in the list.

	MOV SI, FileList
	MOV EDI, KERNEL_ADDRESS
	CALL ReadListFile
	CALL CheckKernel

	MOV CX, [FileCount]
	DEC CX
	JZ StartKernel

NextListFile:
	ADD SI, LIST_ENTRY_SIZE
	PUSH CX
	MOV ECX, [SI + LIST_SIZE]
	LEA BX, [SI + LIST_NAME]
	CALL AddFile
	CALL ReadListFile
	POP CX
	LOOP NextListFile
	JMP StartKernel

; ============================================================
; From a hard disk: \kernel.bin and SfsFiles, with the Simple File System.

LoadFromSfs:
	MOV SI, NoSfsText
	CMP WORD [SB_MAGIC], SFS_MAGIC
	JNE Fail
	CMP WORD [SB_VERSION], SFS_VERSION
	JNE Fail
	CMP DWORD [SB_SIGNATURE], 'Tedi'
	JNE Fail
	CMP DWORD [SB_SIGNATURE + 4], 'SFS'
	JNE Fail
	MOV AX, [SB_SECTORSPERBLOCK]
	OR AX, AX
	JZ Fail
	CMP AX, CHUNK_SIZE / 512
	JA Fail

	MOV SI, KernelName
	CALL FindFile
	MOV EDI, KERNEL_ADDRESS
	CALL ReadSfsFile
	CALL CheckKernel

	MOV SI, SfsFiles
.NextFile:
	CALL FindFile				; Moves SI to the next name.
	CALL AddFile
	PUSH SI
	CALL ReadSfsFile
	POP SI
	CMP BYTE [SI], 0
	JNE .NextFile
	JMP StartKernel

; ============================================================
; Into 32-bit protected mode, and to the kernel.

StartKernel:
	MOV SI, DoneText
	CALL Print

	CLI
	LGDT [GdtPointer]
	MOV EAX, CR0
	OR AL, 1
	MOV CR0, EAX
	JMP CODE_SELECTOR:Protected

[BITS 32]
Protected:
	MOV AX, DATA_SELECTOR
	MOV DS, AX
	MOV ES, AX
	MOV FS, AX
	MOV GS, AX
	MOV SS, AX
	MOV ESP, STACK_ADDRESS
	MOV EAX, BOOTINFO_MAGIC
	MOV EBX, BOOTINFO_ADDRESS
	JMP CODE_SELECTOR:KERNEL_ADDRESS
[BITS 16]

; ============================================================
; In: SI = an entry of the list, EDI = where the file goes. Keeps SI.

ReadListFile:
	PUSH SI
	MOV EAX, [SI + LIST_SECTOR]
	MOV [ReadSector], EAX
	MOV EAX, [SI + LIST_SIZE]
	MOV [ReadLeft], EAX
	MOV [ReadTarget], EDI

.Chunk:
	MOV ECX, [ReadLeft]
	OR ECX, ECX
	JZ .Done
	CMP ECX, CHUNK_SIZE
	JBE .Read
	MOV ECX, CHUNK_SIZE
.Read:
	PUSH ECX
	MOVZX EBX, WORD [SectorSize]
	LEA EAX, [ECX + EBX - 1]
	XOR EDX, EDX
	DIV EBX
	MOV CX, AX
	MOV EAX, [ReadSector]
	ADD [ReadSector], ECX
	MOV BX, CHUNK_SEGMENT
	CALL ReadSectors
	POP ECX
	CALL CopyChunk
	JMP .Chunk

.Done:
	POP SI
	RET

; ============================================================
; In: EAX = the first block, ECX = the size, EDI = where the file goes.

ReadSfsFile:
	MOV [ReadLeft], ECX
	MOV [ReadTarget], EDI

.Block:
	CMP DWORD [ReadLeft], 0
	JE .Done
	CMP EAX, [SB_TOTALBLOCKS]
	JAE .Broken
	MOV [ReadBlockNumber], EAX
	CALL ReadBlock
	MOVZX ECX, WORD [SB_BLOCKSIZE]
	CMP ECX, [ReadLeft]
	JBE .Copy
	MOV ECX, [ReadLeft]
.Copy:
	CALL CopyChunk
	CMP DWORD [ReadLeft], 0
	JE .Done
	MOV EAX, [ReadBlockNumber]
	CALL NextBlock
	JNC .Block

.Broken:
	MOV SI, BrokenText
	JMP Fail

.Done:
	RET

; ============================================================
; In: SI = a path from the root, in lower case, like "apps/shell.bxe". Stops with a message if there is no such file.
; Out: EAX = the first block, ECX = the size, BX = the path, SI = what is after the null of the path.

FindFile:
	MOV [FilePath], SI
	MOV EAX, [SB_ROOTBLOCK]

.Part:
	CALL FindEntry
	JC .Missing
	MOV EDX, EAX
.Skip:
	LODSB
	CMP AL, '/'
	JE .Directory
	OR AL, AL
	JNZ .Skip
	MOV EAX, EDX
	MOV BX, [FilePath]
	RET

.Directory:
	MOV EAX, EDX
	JMP .Part

.Missing:
	MOV SI, NoFileText
	CALL Print
	MOV SI, [FilePath]
	JMP Fail

; ============================================================
; In: EAX = the first block of a directory, SI = a name in lower case, that ends with a null or a "/".
; Out: EAX = the first block of the entry, ECX = its size. Carry if there is no such entry. Keeps SI.

FindEntry:
	MOV [DirectoryBlock], EAX

.Block:
	MOV EAX, [DirectoryBlock]
	CMP EAX, [SB_TOTALBLOCKS]
	JAE .Missing
	CALL ReadBlock
	MOV CX, [SB_BLOCKSIZE]
	SHR CX, 7				; Entries of 128 bytes.
	XOR DI, DI
	PUSH ES
	MOV AX, CHUNK_SEGMENT
	MOV ES, AX

.Entry:
	TEST BYTE [ES:DI + ENTRY_ATTRIBUTES], ATTRIBUTE_USED
	JZ .Next
	CALL SameName
	JNE .Next
	MOV EAX, [ES:DI + ENTRY_FIRSTBLOCK]
	MOV ECX, [ES:DI + ENTRY_BYTES]
	POP ES
	CLC
	RET

.Next:
	ADD DI, ENTRY_SIZE
	LOOP .Entry
	POP ES
	MOV EAX, [DirectoryBlock]
	CALL NextBlock
	MOV [DirectoryBlock], EAX
	JNC .Block

.Missing:
	STC
	RET

; ============================================================
; In: ES:DI = the name of an entry, SI = a name like for FindEntry. Zero flag if they are the same, case ignored.

SameName:
	PUSH AX
	PUSH SI
	PUSH DI

.Char:
	MOV AL, [ES:DI]
	CMP AL, 'A'
	JB .Compare
	CMP AL, 'Z'
	JA .Compare
	ADD AL, 'a' - 'A'
.Compare:
	MOV AH, [SI]
	CMP AH, '/'
	JNE .End
	XOR AH, AH
.End:
	CMP AL, AH
	JNE .Done
	INC SI
	INC DI
	OR AL, AL
	JNZ .Char

.Done:
	POP DI
	POP SI
	POP AX
	RET

; ============================================================
; In: EAX = a block. Out: EAX = the next block of the file, from the block map. Carry at the end of the file.

NextBlock:
	MOV EDX, EAX
	SHR EAX, 7				; MAP_PER_SECTOR
	MOVZX ECX, WORD [SB_SECTORSPERBLOCK]
	MOV EBX, [SB_STARTINGBLOCK]
	IMUL EBX, ECX
	ADD EAX, EBX
	CMP EAX, [MapSector]
	JE .Loaded
	MOV [MapSector], EAX
	MOV CX, 1
	MOV BX, MAP_SEGMENT
	CALL ReadSectors

.Loaded:
	AND DX, MAP_PER_SECTOR - 1
	SHL DX, 2
	MOV BX, DX
	PUSH ES
	MOV AX, MAP_SEGMENT
	MOV ES, AX
	MOV EAX, [ES:BX]
	POP ES
	OR EAX, EAX				; Free: the map is damaged.
	JZ .End
	CMP EAX, [SB_TOTALBLOCKS]	; The values for the end, reserved and bad blocks are all larger.
	JAE .End
	CLC
	RET

.End:
	STC
	RET

; ============================================================
; In: EAX = a block of SFS. Reads it to CHUNK_SEGMENT.

ReadBlock:
	MOVZX ECX, WORD [SB_SECTORSPERBLOCK]
	IMUL EAX, ECX
	MOV BX, CHUNK_SEGMENT
	JMP ReadSectors

; ============================================================
; In: EAX = the first sector, CX = the number of sectors, BX = the segment to read them to. Keeps all registers.

ReadSectors:
	PUSHAD
	MOV [PacketSector], EAX
	MOV [PacketSegment], BX
	MOV [ReadCount], CX
	MOV BP, READ_TRIES

.Again:
	MOV AX, [ReadCount]
	MOV [PacketCount], AX		; The BIOS can change this.
	MOV SI, Packet
	MOV AH, 0x42				; Extended read.
	MOV DL, [BootDrive]
	INT 0x13
	JNC .Done

	XOR AH, AH					; Reset the drive, it can still be starting up.
	MOV DL, [BootDrive]
	INT 0x13
	DEC BP
	JNZ .Again

	MOV SI, ReadErrorText
	JMP Fail

.Done:
	POPAD
	RET

; ============================================================
; Copies ECX bytes from CHUNK_SEGMENT to [ReadTarget], then moves on [ReadTarget] and [ReadLeft].

CopyChunk:
	MOV ESI, CHUNK_SEGMENT * 16
	MOV EDI, [ReadTarget]
	ADD [ReadTarget], ECX
	SUB [ReadLeft], ECX
	; Continues in CopyHigh.

; ============================================================
; Copies ECX bytes from the address ESI to the address EDI, also above 1 MB.
; It loads segments with a limit of 4 GB in protected mode, and goes back to real mode at once. The processor keeps the
; limit ("unreal mode"), so ESI and EDI can be used. This is done for each copy, the BIOS could change the segments.

CopyHigh:
	PUSH DS
	PUSH ES
	CLI
	LGDT [GdtPointer]
	MOV EAX, CR0
	OR AL, 1
	MOV CR0, EAX
	JMP SHORT .Protected
.Protected:
	MOV AX, DATA_SELECTOR
	MOV DS, AX
	MOV ES, AX
	MOV EAX, CR0
	AND AL, 0xFE
	MOV CR0, EAX
	JMP SHORT .Real
.Real:
	XOR AX, AX
	MOV DS, AX
	MOV ES, AX

	CLD
	ADD ECX, 3
	SHR ECX, 2
	A32 REP MOVSD
	STI
	POP ES
	POP DS
	RET

; ============================================================
; Reads the header of the kernel, and makes the files go after its memory. Keeps SI.

CheckKernel:
	PUSH SI
	MOV ESI, KERNEL_ADDRESS
	MOV EDI, KernelHeader
	MOV ECX, 64
	CALL CopyHigh

	MOV SI, KernelHeader
	MOV CX, 15
.Find:
	CMP DWORD [SI], KERNEL_MAGIC
	JE .Found
	ADD SI, 4
	LOOP .Find
	MOV SI, BadKernelText
	JMP Fail

.Found:
	MOV EAX, [SI + 4]			; The end of its memory.
	MOV SI, BadKernelText
	CMP EAX, KERNEL_ADDRESS
	JB Fail
	MOV SI, TooLargeText
	CMP EAX, MEMORY_LIMIT
	JA Fail
	ADD EAX, PAGE_SIZE - 1
	AND EAX, -PAGE_SIZE
	MOV [NextAddress], EAX
	POP SI
	RET

; ============================================================
; Makes room for a file and adds it to BOOTINFO.
; In: BX = its name, ECX = its size. Out: EDI = its address. Keeps EAX, ECX and SI.

AddFile:
	PUSH EAX
	PUSH ECX
	PUSH SI

	MOV SI, TooManyText
	MOV EAX, [INFO_FILECOUNT]
	CMP EAX, BOOT_MAX_FILES
	JAE Fail
	INC DWORD [INFO_FILECOUNT]
	SHL AX, 6					; Entries of 64 bytes.
	ADD AX, INFO_FILES
	MOV DI, AX

	MOV EDX, [NextAddress]
	MOV [DI], EDX
	MOV [DI + 4], ECX
	MOV SI, TooLargeText
	ADD ECX, EDX
	JC Fail
	CMP ECX, MEMORY_LIMIT
	JA Fail
	ADD ECX, PAGE_SIZE - 1
	AND ECX, -PAGE_SIZE
	MOV [NextAddress], ECX

	ADD DI, 8
	MOV SI, BX
	MOV CX, BOOT_NAME_SIZE - 1
.Name:
	LODSB
	OR AL, AL
	JZ .Named
	STOSB
	LOOP .Name
.Named:

	MOV AL, '.'
	CALL PrintChar
	MOV EDI, EDX
	POP SI
	POP ECX
	POP EAX
	RET

; ============================================================
; The memory map of the BIOS (INT 15h, E820h), and the memory below 640 KB.

GetMemory:
	INT 0x12
	MOVZX EAX, AX
	SHL EAX, 10
	MOV [INFO_LOWMEMORY], EAX

	MOV DI, INFO_MEMORY
	XOR EBX, EBX
.Next:
	MOV DWORD [DI + 20], 1		; Valid, for a BIOS that only fills in 20 bytes.
	MOV EAX, 0xE820
	MOV ECX, 24
	MOV EDX, 0x534D4150			; "SMAP"
	INT 0x15
	JC .Done
	CMP EAX, 0x534D4150
	JNE .Done
	CMP CX, 20
	JB .Skip
	TEST BYTE [DI + 20], 1		; Clear: the BIOS says to ignore it.
	JZ .Skip
	INC DWORD [INFO_MEMORYCOUNT]
	ADD DI, 24
	CMP DWORD [INFO_MEMORYCOUNT], BOOT_MAX_MEMORY
	JAE .Done
.Skip:
	OR EBX, EBX
	JNZ .Next
.Done:
	RET

; ============================================================
; The A20 line connects the memory above 1 MB. The BIOS can turn it on, otherwise the keyboard controller, otherwise
; the "fast" way of newer PCs.

EnableA20:
	CALL TestA20
	JNZ .Done

	MOV AX, 0x2401
	INT 0x15
	CALL TestA20
	JNZ .Done

	CALL WaitKeyboard
	MOV AL, 0xD1				; Write the output port.
	OUT 0x64, AL
	CALL WaitKeyboard
	MOV AL, 0xDF				; With A20 on.
	OUT 0x60, AL
	CALL WaitKeyboard
	CALL TestA20
	JNZ .Done

	IN AL, 0x92
	OR AL, 2
	AND AL, 0xFE				; Bit 0 would reset the PC.
	OUT 0x92, AL
	CALL TestA20
	JNZ .Done

	MOV SI, A20Text
	JMP Fail
.Done:
	RET

WaitKeyboard:
	MOV CX, 0xFFFF
.Busy:
	IN AL, 0x64
	TEST AL, 2
	LOOPNZ .Busy
	RET

; Not zero if A20 is on: then 0xFFFF:0x0510 is not the same byte as 0x0000:0x0500. Tries for a while, the keyboard
; controller can be slow.
TestA20:
	PUSH CX
	PUSH DS
	PUSH ES
	XOR AX, AX
	MOV DS, AX
	NOT AX
	MOV ES, AX
	MOV CX, 1000
.Again:
	MOV BYTE [DS:0x0500], 0x00
	MOV BYTE [ES:0x0510], 0xFF
	CMP BYTE [DS:0x0500], 0xFF
	JNE .Done
	LOOP .Again
	CMP AL, AL					; Zero: off.
.Done:
	POP ES
	POP DS
	POP CX
	RET

; ============================================================

Fail:
	CALL Print
.Halt:
	HLT
	JMP .Halt

Print:
	LODSB
	OR AL, AL
	JZ .Done
	CALL PrintChar
	JMP Print
.Done:
	RET

PrintChar:
	PUSHAD
	MOV AH, 0x0E
	MOV BX, 0x0007
	INT 0x10
	POPAD
	RET

; ============================================================

StartText		DB "Starting TediOS", 0
DoneText		DB 13, 10, 0
A20Text			DB 13, 10, "The memory above 1 MB could not be turned on.", 0
ReadErrorText	DB 13, 10, "The boot disk could not be read.", 0
NoSfsText		DB 13, 10, "This disk is not formatted by TediOS.", 0
NoFileText		DB 13, 10, "This file is not on the disk: /", 0
BadKernelText	DB 13, 10, "KERNEL.BIN is not a TediOS kernel.", 0
BrokenText		DB 13, 10, "A file on this disk is damaged.", 0
TooLargeText	DB 13, 10, "The files do not fit in the memory below 4 MB.", 0
TooManyText		DB 13, 10, "There are too many files to load.", 0

KernelName		DB "kernel.bin", 0

; For disk X:. Tools\ImageBuilder has the same files for the CD, see BootFilePaths in ImageFiles.cs.
SfsFiles		DB "apps/shell.bxe", 0
				DB "system/libraries/tedios.bxl", 0
				DB 0

BootDrive		DB 0

ALIGN 8
Gdt:
	DQ 0
	DQ 0x00CF9A000000FFFF		; CODE_SELECTOR: 4 GB from 0, 32-bit code.
	DQ 0x00CF92000000FFFF		; DATA_SELECTOR: 4 GB from 0, data.
GdtEnd:
GdtPointer:
	DW GdtEnd - Gdt - 1
	DD Gdt

ALIGN 4
Packet:
	DB 16, 0
PacketCount:
	DW 0
	DW 0
PacketSegment:
	DW 0
PacketSector:
	DD 0, 0

ReadCount		DW 0
ALIGN 4
NextAddress		DD 0
ReadSector		DD 0
ReadLeft		DD 0
ReadTarget		DD 0
ReadBlockNumber	DD 0
DirectoryBlock	DD 0
FilePath		DW 0
ALIGN 4
MapSector		DD 0xFFFFFFFF
KernelHeader	TIMES 64 DB 0

; Whole sectors, for the CD and the disk boot files.
	TIMES (512 - ($ - $$) % 512) % 512 DB 0
