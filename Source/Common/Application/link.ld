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
  .init_array : { KEEP(*(.init_array .init_array.* .ctors .ctors.*)) } /* Must stay empty: nothing calls them. */
  .bss : { *(.bss .bss.* .gnu.linkonce.b.*) *(COMMON) }
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
