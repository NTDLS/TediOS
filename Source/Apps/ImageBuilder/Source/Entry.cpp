////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ENTRY_CPP_
#define _ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Creates the bootable images of TediOS in TediOS, for Images\Build.bat: a CD (see CdImage.h) or a USB stick (see UsbImage.h). It makes exactly the same
        images as Tools\ImageBuilder on Windows, which also has disks for Bochs.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "../../ApplicationBuilder/Source/Files.h"
#include "CdImage.h"
#include "FatImage.h"
#include "UsbImage.h"

static const char HelpText[] =
	"ImageBuilder: creates the bootable images of TediOS.\n"
	"\n"
	"Usage:\n"
	"  ImageBuilder cd <image> <directory...>\n"
	"  ImageBuilder usb <image> <size in MB> <directory...>\n"
	"  ImageBuilder efi <file> <loader>\n"
	"\n"
	"For cd and usb, the contents of the directories are combined into the root of the image. They must have the kernel, the shell, its library and\n"
	"the boot loaders, see Images\\Build.bat.\n"
	"efi makes the partition for UEFI from bootx64.efi. Install also writes it to a disk.\n"
	"\n"
	"Exit codes: 0 done, 1 failed.\n";

static char sImagePath[APPLICATION_MAX_PATH];	//For FailBuild().

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The classes of ApplicationBuilder call it too.
void FailBuild(const char *sFormat, ...)
{
	char sReason[1024];
	va_list Arguments;
	va_start(Arguments, sFormat);
	vsnprintf(sReason, sizeof(sReason), sFormat, Arguments);
	va_end(Arguments);
	printf("Failed to create %s: %s\n", sImagePath, sReason);
	Exit(1);
	for(;;) { }
}

static void CreateEfi(const String &Output, const String &LoaderPath)
{
	uint uLoaderBytes, uBytes;
	byte *pLoader = Files::ReadAll(LoaderPath, &uLoaderBytes);
	const byte *pImage = FatImage::CreateForDisk(pLoader, uLoaderBytes, &uBytes);
	ImageWriter Writer(Output);
	Writer.WriteAt(0, pImage, uBytes);
	Writer.Finish(uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[APPLICATION_MAX_PATH];
	List<String> Words;
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		Words.Add(sWord);
	}
	const bool bCd = Words.Count() >= 3 && Words[0].Is("cd");
	const bool bUsb = Words.Count() >= 4 && Words[0].Is("usb") && atoi(Words[2].Text()) > 0;
	const bool bEfi = Words.Count() == 3 && Words[0].Is("efi");
	if(!bCd && !bUsb && !bEfi)
	{
		printf("%s", HelpText);
		return 1;
	}

	const String Output = Files::Full(Words[1].Text());
	strcpy(sImagePath, Output.Text());
	if(bEfi)
	{
		CreateEfi(Output, Files::Full(Words[2].Text()));
		return 0;
	}
	List<String> Sources;
	for(uint uWord = bCd ? 2 : 3; uWord < Words.Count(); uWord++)
	{
		Sources.Add(Files::Full(Words[uWord].Text()));
	}
	if(bCd)
	{
		CdImage::Create(Output, Sources);
	}
	else{
		UsbImage::Create(Output, (uint)atoi(Words[2].Text()), Sources);
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
