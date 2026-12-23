////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EFI_H_
#define _EFI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What EfiLoader.cpp uses of the firmware. See the "UEFI Specification": the names are other ones, but the fields are in the same order.
        Functions that are not used are only a "void *", so that the others are in the right place.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Source/Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define EFIAPI	__attribute__((ms_abi))

typedef uintptr_t EFISTATUS;			//0 if it worked. Errors have the highest bit.
typedef void *EFIHANDLE;

#define EFI_LOAD_ERROR				0x8000000000000001ull

typedef struct _tag_Efi_Guid {
	uint uPart1;
	ushort uPart2;
	ushort uPart3;
	byte uPart4[8];
} EFIGUID;

#define EFI_GUID_LOADED_IMAGE	{ 0x5B1B31A1, 0x9562, 0x11D2, { 0x8E, 0x3F, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B } }
#define EFI_GUID_DEVICE_PATH	{ 0x09576E91, 0x6D3F, 0x11D2, { 0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B } }
#define EFI_GUID_BLOCK_IO		{ 0x964E5B21, 0x6459, 0x11D2, { 0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B } }
#define EFI_GUID_FILE_SYSTEM	{ 0x964E5B22, 0x6459, 0x11D2, { 0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B } }
#define EFI_GUID_GRAPHICS		{ 0x9042A9DE, 0x23DC, 0x4A38, { 0x96, 0xFB, 0x7A, 0xDE, 0xD0, 0x80, 0x51, 0x6A } }
#define EFI_GUID_EDID_ACTIVE	{ 0xBD8C1056, 0x9F36, 0x44EC, { 0x92, 0xA8, 0xA6, 0x33, 0x7F, 0x81, 0x79, 0x86 } }
#define EFI_GUID_ACPI_20		{ 0x8868E871, 0xE4F1, 0x11D3, { 0xBC, 0x22, 0x00, 0x80, 0xC7, 0x3C, 0x88, 0x81 } }
#define EFI_GUID_ACPI_10		{ 0xEB9D2D30, 0x2D88, 0x11D3, { 0x9A, 0x16, 0x00, 0x90, 0x27, 0x3F, 0xC1, 0x4D } }

typedef struct _tag_Efi_Table_Header {
	ui64 uSignature;
	uint uRevision;
	uint uHeaderSize;
	uint uChecksum;
	uint uReserved;
} EFITABLEHEADER;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Types of memory. The first ones are free when the firmware has let go of the PC.
#define EFI_MEMORY_LOADER_CODE		1
#define EFI_MEMORY_LOADER_DATA		2
#define EFI_MEMORY_BOOT_CODE		3
#define EFI_MEMORY_BOOT_DATA		4
#define EFI_MEMORY_FREE				7

#define EFI_ALLOCATE_BELOW			1		//Anywhere, but all of it below the address.

typedef struct _tag_Efi_Memory {
	uint uType;
	uint uReserved;
	ui64 uAddress;
	ui64 uVirtualAddress;
	ui64 uPages;							//Of 4096 bytes.
	ui64 uAttributes;
} EFIMEMORY;

typedef struct _tag_Efi_Boot_Services {
	EFITABLEHEADER Header;
	void *Priority[2];
	EFISTATUS (EFIAPI *AllocatePages)(uint uHow, uint uType, uintptr_t uPages, ui64 *pAddress);
	EFISTATUS (EFIAPI *FreePages)(ui64 uAddress, uintptr_t uPages);
	EFISTATUS (EFIAPI *GetMemoryMap)(uintptr_t *pBytes, EFIMEMORY *pMap, uintptr_t *pKey, uintptr_t *pEntryBytes, uint *pVersion);
	void *Pool[2];
	void *Events[6];
	void *Protocols[3];
	EFISTATUS (EFIAPI *HandleProtocol)(EFIHANDLE Handle, const EFIGUID *pGuid, void **pInterface);
	void *Reserved;
	void *RegisterProtocolNotify;
	EFISTATUS (EFIAPI *LocateHandle)(uint uHow, const EFIGUID *pGuid, void *pKey, uintptr_t *pBytes, EFIHANDLE *pHandles);
	void *LocateDevicePath;
	void *InstallConfigurationTable;
	void *Images[4];
	EFISTATUS (EFIAPI *ExitBootServices)(EFIHANDLE Image, uintptr_t uKey);
	void *GetNextMonotonicCount;
	EFISTATUS (EFIAPI *Stall)(uintptr_t uMicroseconds);
	EFISTATUS (EFIAPI *SetWatchdogTimer)(uintptr_t uSeconds, ui64 uCode, uintptr_t uBytes, const ushort *sText);
	void *Drivers[2];
	void *OpenProtocols[3];
	void *Libraries[2];
	EFISTATUS (EFIAPI *LocateProtocol)(const EFIGUID *pGuid, void *pRegistration, void **pInterface);
} EFIBOOTSERVICES;

typedef struct _tag_Efi_Text_Output {
	void *Reset;
	EFISTATUS (EFIAPI *OutputString)(struct _tag_Efi_Text_Output *pThis, const ushort *sText);
} EFITEXTOUTPUT;

typedef struct _tag_Efi_Configuration {
	EFIGUID Guid;
	void *pTable;
} EFICONFIGURATION;

typedef struct _tag_Efi_System_Table {
	EFITABLEHEADER Header;
	const ushort *sVendor;
	uint uFirmwareRevision;
	EFIHANDLE InputHandle;
	void *pInput;
	EFIHANDLE OutputHandle;
	EFITEXTOUTPUT *pOutput;
	EFIHANDLE ErrorHandle;
	EFITEXTOUTPUT *pError;
	void *pRuntimeServices;
	EFIBOOTSERVICES *pBootServices;
	uintptr_t uTables;
	EFICONFIGURATION *pTables;
} EFISYSTEMTABLE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Efi_Loaded_Image {
	uint uRevision;
	EFIHANDLE ParentHandle;
	EFISYSTEMTABLE *pSystemTable;
	EFIHANDLE DeviceHandle;					//The partition that the loader is on.
} EFILOADEDIMAGE;

//A path is a row of these, each with its own data behind it. The last one has the type EFI_PATH_END.
typedef struct _tag_Efi_Device_Path {
	byte uType;
	byte uSubType;
	byte uLength[2];						//With this header.
} EFIDEVICEPATH;

#define EFI_PATH_END				0x7F
#define EFI_PATH_MESSAGING			3
#define EFI_PATH_USB				5		//Subtype of EFI_PATH_MESSAGING.

typedef struct _tag_Efi_Block_Media {
	uint uMediaId;
	byte bRemovable;
	byte bPresent;
	byte bPartition;
	byte bReadOnly;
	byte bWriteCaching;
	uint uBlockSize;
	uint uAlignment;
	ui64 uLastBlock;
} EFIBLOCKMEDIA;

typedef struct _tag_Efi_Block_Io {
	ui64 uRevision;
	EFIBLOCKMEDIA *pMedia;
	void *Reset;
	EFISTATUS (EFIAPI *ReadBlocks)(struct _tag_Efi_Block_Io *pThis, uint uMediaId, ui64 uBlock, uintptr_t uBytes, void *pOut);
} EFIBLOCKIO;

typedef struct _tag_Efi_File {
	ui64 uRevision;
	EFISTATUS (EFIAPI *Open)(struct _tag_Efi_File *pThis, struct _tag_Efi_File **pOut, const ushort *sPath, ui64 uMode, ui64 uAttributes);
	EFISTATUS (EFIAPI *Close)(struct _tag_Efi_File *pThis);
	void *Delete;
	EFISTATUS (EFIAPI *Read)(struct _tag_Efi_File *pThis, uintptr_t *pBytes, void *pOut);
} EFIFILE;

#define EFI_FILE_READ				1

typedef struct _tag_Efi_File_System {
	ui64 uRevision;
	EFISTATUS (EFIAPI *OpenVolume)(struct _tag_Efi_File_System *pThis, EFIFILE **pRoot);
} EFIFILESYSTEM;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Formats of the pixels.
#define EFI_PIXEL_RGB				0		//4 bytes, red is the first one.
#define EFI_PIXEL_BGR				1
#define EFI_PIXEL_MASKS				2

typedef struct _tag_Efi_Graphics_Mode_Info {
	uint uVersion;
	uint uWidth;
	uint uHeight;
	uint uPixelFormat;
	uint uMasks[4];							//Red, green, blue and what is not used.
	uint uPixelsPerLine;
} EFIGRAPHICSMODEINFO;

typedef struct _tag_Efi_Graphics_Mode {
	uint uCount;							//Of modes.
	uint uCurrent;
	EFIGRAPHICSMODEINFO *pInfo;
	uintptr_t uInfoBytes;
	ui64 uAddress;
	uintptr_t uBytes;
} EFIGRAPHICSMODE;

typedef struct _tag_Efi_Graphics {
	EFISTATUS (EFIAPI *QueryMode)(struct _tag_Efi_Graphics *pThis, uint uMode, uintptr_t *pInfoBytes, EFIGRAPHICSMODEINFO **pInfo);
	EFISTATUS (EFIAPI *SetMode)(struct _tag_Efi_Graphics *pThis, uint uMode);
	void *Blt;
	EFIGRAPHICSMODE *pMode;
} EFIGRAPHICS;

typedef struct _tag_Efi_Edid {				//What the monitor says about itself.
	uint uBytes;
	const byte *pData;
} EFIEDID;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
