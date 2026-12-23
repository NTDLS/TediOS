////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _INSTALLER_H_
#define _INSTALLER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Puts TediOS on a formatted disk, so that the PC can start from it. The Install application uses it, with a screen or from the
        command line, and so can any other tool. It has no screen of its own, and does not ask anything. To install on a new disk, format it
        first with PhysicalDisks::Format().

        - The applications go to the directory Apps of the disk, which is created if needed. The shell is one of them.
        - The directory System, with everything in it like the icons, goes to System of the disk. Only its Startup.sh,
          Associations.yaml, Network.yaml and Preferences.yaml stay as they are if they are there: those are the user's.
        - The directory AppData, with what applications start with like the shortcuts of Desktop, goes to AppData of the disk.
          Only the files that are not there yet: the others are the user's now.
        - The kernel goes to \KERNEL.BIN.
        - The boot loader, boot\DISKBOOT.BIN, goes to the space that the disk reserves for it.
        - The marker AppData\Install\Install.yaml, last of all: a disk only counts as installed (IsInstalled()) when everything else is there.
          It has the date and time, the drive letter and the version of TediOS. Only that the file exists is used, not what is in it.
    Everything comes from the TediOS CD if it is in the drive, and otherwise from another disk that has TediOS, like the USB stick that
        it started from. Other files with the same name are replaced, so it can also be used to update TediOS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../SysCall.H"
#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INSTALL_APPS_DIRECTORY		"Apps"
#define INSTALL_SYSTEM_DIRECTORY	"System"
#define INSTALL_APPDATA_DIRECTORY	"AppData"
#define INSTALL_KERNEL_FILE			"KERNEL.BIN"
#define INSTALL_BOOT_FILE			"boot\\DISKBOOT.BIN"
#define INSTALL_UEFI_FILE			"boot\\EFIBOOT.BIN"		//The same for a PC with UEFI.
#define INSTALL_MARKER_DIRECTORY	"AppData\\Install"
#define INSTALL_MARKER_FILE			"AppData\\Install\\Install.yaml"

//Called before each file with the percent of all the bytes that are copied, and the name of the file. pWhat is NULL at the end.
typedef void (*INSTALLPROGRESS)(uint uPercent, const char *sWhat, void *pUserData);

class Installer {
public:
	//Does the disk have TediOS that was installed on it: a file system with the kernel and the marker? A CD or a USB stick that TediOS
	//	can be installed from does not, and nor does a disk where an installation did not finish.
	static bool IsInstalled(char cDisk);

	//The letter of the first disk that IsInstalled(), 0 if there is none.
	static char FindInstalled(void);

	//Does the disk have what TediOS is installed from: the kernel and the boot loader?
	static bool HasTediOS(char cDisk);

	//Where TediOS comes from: the CD if it is in the drive, otherwise the first other disk that has it, not cTarget. 0 if there is none.
	static char FindSource(char cTarget);

	//Copies everything from cSource to the formatted disk cTarget. pProgress can be NULL. False with the reason in sError.
	static bool Install(char cSource, char cTarget, INSTALLPROGRESS pProgress, void *pUserData, char *sError, uint uErrorSize);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
