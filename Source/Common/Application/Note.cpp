////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A note in each application and library, which says for which version of the system calls it was built. The kernel does not load one that has
        another version. "readelf -n" displays it, together with the build ID that the linker makes. See ELFNOTE in Elf.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Elf.h"
#include "../SysCall.H"

#define TEXT_OF(Value)		#Value
#define VALUE_OF(Macro)		TEXT_OF(Macro)

//Assembly, because the compiler can not make a section with this type.
__asm__(
	".pushsection .note.tedios, \"a\", @note\n"
	".balign 4\n"
	".long 7, 4, " VALUE_OF(ELFNOTE_VERSION) "\n"	//The size of the name, the size of the version, and the type.
	".asciz \"" ELFNOTE_TEDIOS "\"\n"
	".balign 4\n"
	".long " VALUE_OF(SYSCALL_VERSION) "\n"
	".popsection");
