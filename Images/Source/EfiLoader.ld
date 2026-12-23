/* BOOTX64.EFI: the header in EfiStart.asm, then the parts as they will be in memory. objcopy writes it as a flat file. */
OUTPUT_FORMAT("elf64-x86-64")
ENTRY(EfiStart)
SECTIONS
{
  . = 0;
  .header : { *(.header) . = ALIGN(4096); }
  .text : {
    _text = .;
    *(.text .text.*)
    *(.rodata .rodata.*)
    . = ALIGN(4096);
  }
  _text_size = SIZEOF(.text);
  .data : {
    _data = .;
    *(.data .data.*)
    *(.bss .bss.* COMMON)
    BYTE(0)
    . = ALIGN(4096);
  }
  _data_size = SIZEOF(.data);
  /* Addresses that nobody would correct. The table of the linker itself has 3 entries of 8 bytes. */
  .got : { *(.got) }
  .got.plt : { *(.got.plt) }
  ASSERT(SIZEOF(.got) == 0 && SIZEOF(.got.plt) <= 24, "The loader has a table of addresses, see EfiLoader.cpp.")
  .reloc ALIGN(4096) : { _reloc = .; *(.reloc) . = ALIGN(4096); }
  _image_size = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
