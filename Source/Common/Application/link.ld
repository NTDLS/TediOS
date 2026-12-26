/* For applications and libraries. The result is an ordinary ELF file, which the kernel loads: see Source/Apps/Kernel/Source/Core/ElfImage.h. */
PHDRS
{
  shared PT_LOAD FILEHDR PHDRS FLAGS(5); /* Read, execute. */
  private PT_LOAD FLAGS(6);              /* Read, write. */
  dynamic PT_DYNAMIC FLAGS(4);
  note PT_NOTE FLAGS(4);
  tls PT_TLS FLAGS(4);
}

SECTIONS
{
  /* PROCESS_IMAGE_ADDRESS in Common/SysCall.H. Libraries are linked for address 0, and the kernel gives each one its own. */
  . = SEGMENT_START("text-segment", 0x8000000000) + SIZEOF_HEADERS;

  /* What the kernel needs to load the file. */
  .note : { *(.note.gnu.build-id) *(.note.tedios) } :shared :note
  .hash : { *(.hash) } :shared
  .dynsym : { *(.dynsym) }
  .dynstr : { *(.dynstr) }
  .gnu.version : { *(.gnu.version) }
  .gnu.version_d : { *(.gnu.version_d) }
  .gnu.version_r : { *(.gnu.version_r) }
  .rela.dyn : { *(.rela.*) }
  .dynamic : { *(.dynamic) } :shared :dynamic

  .text : { *(.text .text.* .gnu.linkonce.t.*) } :shared
  .rodata : { *(.rodata .rodata.* .gnu.linkonce.r.*) *(.gcc_except_table .gcc_except_table.*) }
  /* How exceptions of C++ go back through functions. Only code that uses them has it. The 0 is the end, see Newlib/Application/Start.cpp. */
  .eh_frame : { HIDDEN(__eh_frame_start = .); KEEP(*(.eh_frame .eh_frame.*)) LONG(0) }
  /* The kernel puts addresses in these, before anything runs. They never change after that. */
  .data.rel.ro : { *(.data.rel.ro .data.rel.ro.* .gnu.linkonce.d.rel.ro.*) }
  .got : { *(.got .got.*) }

  /* Up to here, all processes share the same memory of a library. Each has its own copy of the rest, which starts on another page. It has the same
     place in its page as in the file, so that the file needs no gap. */
  . = ALIGN(4096) + (. & 4095);
  /* The variables with thread_local. Each thread gets a copy, see API/Threads.cpp. Only an application can have them, not a library. */
  .tdata : { HIDDEN(__tls_start = .); *(.tdata .tdata.* .gnu.linkonce.td.*) HIDDEN(__tls_data_end = .); } :private :tls
  .tbss : { *(.tbss .tbss.* .gnu.linkonce.tb.*) *(.tcommon) } :private :tls
  HIDDEN(__tls_size = SIZEOF(.tbss) ? ADDR(.tbss) + SIZEOF(.tbss) - ADDR(.tdata) : SIZEOF(.tdata));
  HIDDEN(__tls_alignment = MAX(ALIGNOF(.tdata), ALIGNOF(.tbss)));
  .data : { *(.data .data.* .gnu.linkonce.d.*) } :private
  /* The constructors of global objects. Only applications with Newlib call them, see Newlib/Application/Start.cpp. In all others this must stay empty.
     Those with an init_priority are first, like std::cout. The compiler numbers .ctors the other way around, and SORT_BY_INIT_PRIORITY knows that. */
  .init_array : {
    HIDDEN(__init_array_start = .);
    KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*))) KEEP(*(.init_array .ctors))
    HIDDEN(__init_array_end = .);
  }
  /* Functions that are called at the end, in the same applications. */
  .fini_array : {
    HIDDEN(__fini_array_start = .);
    KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*))) KEEP(*(.fini_array .dtors))
    HIDDEN(__fini_array_end = .);
  }
  .bss : { *(.bss .bss.* .gnu.linkonce.b.*) *(COMMON) }
  /DISCARD/ : { *(.comment) *(.note.*) }
}
