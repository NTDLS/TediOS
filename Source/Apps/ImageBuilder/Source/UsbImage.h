////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _USBIMAGE_H_
#define _USBIMAGE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Creates a bootable USB stick: a disk with the Simple File System of TediOS, like a hard disk after "install" (see Documentation/Kernel/SFS-Format.md and
        Documentation/Kernel/Boot.md). The loader reads the file system, like on a hard disk. PCs with UEFI start it from a small partition at the end, see
        FatImage.h.
    Every file and directory has the date 2000-01-01, and the UID of the disk comes from the contents of the files: the same files always give exactly the
        same image.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/SFSFormat.H"

#include "ImageFiles.h"
#include "ImageWriter.h"

class UsbImage {
public:
	static void Create(const String &Path, uint uMegabytes, const List<String> &Sources);

private:
	UsbImage(ImageFiles *pFiles, uint uMegabytes);
	void PlaceFiles(void);
	uint UseBlocks(uint uCount);
	void Write(ImageWriter *pWriter, const byte *pLoader, uint uLoaderBytes, const byte *pEfi, uint uEfiBytes);
	void WriteBlocks(ImageWriter *pWriter, uint uBlock, const void *pData, uint uBytes);
	void BuildSuperBlock(const byte *pLoader, SUPERBLOCK *pOut);

	ImageFiles *pFiles;
	uint uDiskSectors;
	uint uSectors;		//Of the Simple File System, without the partition for UEFI.
	uint uBlockSize;
	uint uTotalBlocks;
	uint uMapStart;
	uint uMapBlocks;
	uint uRootBlock;
	uint *pMap;			//For each block, the next one of the same file.
	uint uNextBlock;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
