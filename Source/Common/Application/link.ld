/* For applications and libraries. ApplicationBuilder makes the .BXE or .BXL from the result, see BinaryFile.cs. */
SECTIONS
{
  . = 0x8000000000; /* PROCESS_IMAGE_ADDRESS in Common/SysCall.H. The kernel gives each library an address of its own. */
  .text : { *(.text .text.* .gnu.linkonce.t.*) }
  .rodata : { *(.rodata .rodata.* .gnu.linkonce.r.*) }
  .relro : { *(.data.rel.ro .data.rel.ro.* .gnu.linkonce.d.rel.ro.*) *(.got .got.*) }

  /* Up to here, all processes share the same memory of a library. Each has its own copy of the rest. */
  . = ALIGN(4096);
  HIDDEN(_data = .);
  .data : { *(.data .data.* .gnu.linkonce.d.*) }
  /* The constructors of global objects. Only applications with Newlib call them, see Newlib/Application/Start.cpp. In all others this must stay empty. */
  .init_array : {
    HIDDEN(__init_array_start = .);
    KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*))) KEEP(*(.init_array .ctors .ctors.*))
    HIDDEN(__init_array_end = .);
  }
  .bss : { *(.bss .bss.* .gnu.linkonce.b.*) *(COMMON) }
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
