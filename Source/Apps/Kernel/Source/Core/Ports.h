////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PORTS_H_
#define _PORTS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads and writes I/O ports, which is how the processor talks to most hardware.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define outportb(port, value) __asm__ ("outb %%al,%%dx"  : : "a" (value), "d" (port))
#define outportl(port, value) __asm__ ("outl %%eax,%%dx" : : "a" (value), "d" (port))
#define outportw(port, value) __asm__ ("outw %%ax,%%dx"  : : "a" (value), "d" (port))

#define inportb(port)({ unsigned char _v; __asm__ volatile ("inb %%dx,%%al" : "=a" (_v) : "d" (port)); _v;})
#define inportl(port)({uint _v; __asm__ volatile ("inl %%dx,%%eax":"=a" (_v) : "d" (port)); _v;})
#define inportw(port)({ushort _v; __asm__ volatile ("inw %%dx,%%ax":"=a" (_v) : "d" (port)); _v;})

//Many 2-byte values with one instruction. Much faster in a virtual machine, where every single in and out is slow.
#define outportsw(port, pData, uCount) ({ const void *_p = (pData); uintptr_t _n = (uCount); \
	__asm__ volatile ("cld; rep outsw" : "+S" (_p), "+c" (_n) : "d" (port) : "memory"); })
#define inportsw(port, pData, uCount) ({ void *_p = (pData); uintptr_t _n = (uCount); \
	__asm__ volatile ("cld; rep insw" : "+D" (_p), "+c" (_n) : "d" (port) : "memory"); })

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
