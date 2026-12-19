OUTPUT_FORMAT("binary")
phys = 0x00180000; /* Must match PROGRAM_LOAD_ADDRESS in Common/SysCall.H */
SECTIONS
{
  .text phys : AT(phys) {
    _code = .;
    *(.text .text.* .gnu.linkonce.t.*)
    *(.rodata .rodata.* .rdata .rdata.* .gnu.linkonce.r.*)
    . = ALIGN(4096);
  }
  .data : AT(phys + (_data - _code))
  {
    _data = .;
    *(.data .data.* .gnu.linkonce.d.*)
    . = ALIGN(4096);
  }
  .bss : AT(phys + (_bss - _code))
  {
    _bss = .;
    *(.bss .bss.* .gnu.linkonce.b.*)
    *(COMMON)
    . = ALIGN(4096);
  }
  _end = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}