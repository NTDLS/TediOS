////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CDIMAGE_H_
#define _CDIMAGE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Creates a bootable CD: ISO 9660 with an El Torito boot record, which has an entry for a BIOS and one for UEFI (see FatImage.h). File names can have more
        characters than ISO 9660 allows (see ImageFiles.h), and have the case that they have on the disk, which TediOS also displays. The standard asks for
        upper case, but the CD driver of TediOS ignores the case. The directories are still sorted by the name in lower case.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ImageFiles.h"
#include "ImageWriter.h"

class CdImage {
public:
	static void Create(const String &Path, const List<String> &Sources);

private:
	CdImage(ImageFiles *pFiles);
	uint PlaceFiles(void);
	byte *GetDirectoryData(const ImageItem *pDirectory, uint *pBytes);
	byte *GetBootFile(const List<ImageItem *> &Loaded);
	void WriteVolume(ImageWriter *pWriter, uint uTableBytes);
	void WriteBootRecord(ImageWriter *pWriter);
	uint WritePathTable(byte *pOut, bool bBig);	//Returns its size. With NULL, that is all it does.

	ImageFiles *pFiles;
	ImageItem *pBootFile;
	byte *pEfi;
	uint uEfiBytes;
	uint uTableSectors;		//Of one of the two.
	uint uEfiSector;		//After all files, it is not one of them.
	uint uSectorCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
