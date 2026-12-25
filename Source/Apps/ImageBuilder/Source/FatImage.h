////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FATIMAGE_H_
#define _FATIMAGE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Creates what UEFI starts from: a small FAT16 partition with the loader for it as \EFI\BOOT\BOOTX64.EFI (EfiLoader.cpp). UEFI can read no other file
        system. On a disk it is after the Simple File System, where that has left room for it. A CD has one with also the files that the loader needs, in the
        directory TEDIOS: the loader does not know ISO 9660.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ImageFiles.h"

class FatImage {
public:
	//The partition of a disk, up to the last sector that is in use. The rest of it is free, so it does not matter what is there.
	static byte *CreateForDisk(const byte *pLoader, uint uLoaderBytes, uint *pBytes);
	//All of the partition for a CD, with the files for the loader.
	static byte *CreateForCd(const ImageItem *pLoader, const List<ImageItem *> &Loaded, uint *pBytes);

private:
	FatImage(uint uSectors);
	void WriteLoader(const byte *pLoader, uint uBytes);
	uint AddDirectory(byte *pEntry, const char *sName, uint uParent);
	void WriteFile(byte *pEntry, const char *sName, const byte *pData, uint uBytes);
	uint UseClusters(uint uCount);
	void SetNext(uint uCluster, uint uNext);
	uint RootOffset(void) const;
	uint ClusterOffset(uint uCluster) const;

	uint uFatSectors;
	byte *pImage;
	uint uBytes;
	uint uNextCluster;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
