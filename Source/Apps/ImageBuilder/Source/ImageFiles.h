////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGEFILES_H_
#define _IMAGEFILES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Everything that belongs on an image.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../ApplicationBuilder/Source/Strings.h"

#define KERNEL_FILE		"kernel.bin"
#define EFI_FILE		"boot\\efiboot.bin"	//The partition for UEFI on a disk, see FatImage.h. Install writes it too.
#define BOOT_FILES		2					//How many there are in BootFiles.

//What the boot loader puts on disk X:, the same as in Loader.asm: the shell, and the library that it uses.
extern const char *const BootFiles[BOOT_FILES];

//A file or directory on the image.
class ImageItem {
public:
	ImageItem(void);
	byte *Load(void) const;			//The contents of a file, for free().

	String Name;					//In lower case: to find and sort items, and to see that two are not the same.
	String DisplayName;				//As it is on the disk: the name that the CD and the USB stick show.
	String Path;					//From the root of the image, in lower case, like "apps\shell.bxe". Empty for the root.
	bool bDirectory;
	uint uStart;					//Where it starts on the image: a sector of the CD, or a block of the USB stick.
	uint uSize;						//In bytes. Of a directory: the list of its items on the image.

	String Source;					//Of a file: where it is on the disk.

	ImageItem *pParent;				//Of a directory. NULL for the root.
	List<String> Sources;			//The directories on the disk with the contents.
	List<ImageItem *> Items;		//Sorted by name.
	uint uNumber;					//The place in the list of all directories, the root is 1.
};

class ImageFiles {
public:
	//Finds all files. The contents of the directories are combined into the root of the image. A USB stick can have every name that the Simple File System
	//	allows, like with spaces. A CD allows fewer names, and what has another one is left out with a warning.
	ImageFiles(const List<String> &Sources, bool bForCd);
	ImageItem *GetFile(const char *sPath);	//Ends the application if it is not there.

	List<ImageItem *> Directories;	//The root comes first. The others are by depth, then by name, like the CD needs them.
	List<ImageItem *> AllFiles;		//Those of all directories, in the order of the directories.

private:
	void ReadDirectory(ImageItem *pDirectory, bool bForCd);
	void AddItem(ImageItem *pDirectory, const String &Source, bool bDirectory, bool bForCd);
};

//Numbers as they are on a disk. The processor stores them like the little one.
inline void Put16(byte *pOut, uint uValue) { *(ushort *)pOut = (ushort)uValue; }
inline void Put32(byte *pOut, uint uValue) { *(uint *)pOut = uValue; }
inline uint Get32(const byte *pIn) { return *(const uint *)pIn; }
inline uint DivideUp(uint uValue, uint uDivisor) { return (uint)(((ui64)uValue + uDivisor - 1) / uDivisor); }

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
