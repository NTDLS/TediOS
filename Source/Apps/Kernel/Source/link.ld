OUTPUT_FORMAT("binary")
ENTRY(start)
phys = 0x00100000;
SECTIONS
{
  .text phys : AT(phys) {
    __code = .;
    *(.text .text.* .gnu.linkonce.t.*)
    *(.rodata .rodata.* .rdata .rdata.* .gnu.linkonce.r.*)
    . = ALIGN(4096);
  }
  .data : AT(phys + (__data - __code))
  {
    __data = .;
    *(.data .data.* .gnu.linkonce.d.*)
    . = ALIGN(4096);
  }
  .bss : AT(phys + (__bss - __code))
  {
    __bss = .;
    *(.bss .bss.* .gnu.linkonce.b.*)
    *(COMMON)
    . = ALIGN(4096);
  }
  __end = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}