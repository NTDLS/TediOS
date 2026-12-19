////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GDT_C
#define _GDT_C
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Global Descriptor Table management. Defines the memory segments for kernel mode and user mode, and the Task
    State Segment that tells the processor which stack to use when it enters the kernel. Each CPU has its own TSS, and
    the TSS that a CPU loaded tells which CPU it is, see GDT_CpuIndex().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "GDT.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/* Defines a GDT entry */
struct gdt_entry
{
    ushort limit_low;
    ushort base_low;
    unsigned char base_middle;
    unsigned char access;
    unsigned char granularity;
    unsigned char base_high;
} __attribute__((packed));

struct gdt_ptr
{
    ushort limit;
    uint base;
} __attribute__((packed));

/* The Task State Segment. We do not use hardware task switching, the processor only reads
*  ss0:esp0 from it: the kernel stack to switch to when an interrupt arrives in user mode */
struct tss_entry
{
    uint prev_tss;
    uint esp0; //The kernel stack of the thread that runs, see GDT_SetKernelStack().
    uint ss0;
    uint unused[22];
    ushort trap;
    ushort iomap_base;
} __attribute__((packed));

/* Our GDT: the null entry, 4 segments and a TSS for each CPU. Then our special GDT pointer */
#define FIRST_TSS_ENTRY (FIRST_TSS_SELECTOR / 8)
#define GDT_ENTRIES (FIRST_TSS_ENTRY + MAX_CPUS)
struct gdt_entry gdt[GDT_ENTRIES];
struct gdt_ptr gp;

static struct tss_entry tss[MAX_CPUS];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/* Setup a descriptor in the Global Descriptor Table */
void GDT_Set_Gate(int num, uint base, uint limit, unsigned char access, unsigned char gran)
{
    /* Setup the descriptor base address */
    gdt[num].base_low = (base & 0xFFFF);
    gdt[num].base_middle = (base >> 16) & 0xFF;
    gdt[num].base_high = (base >> 24) & 0xFF;

    /* Setup the descriptor limits */
    gdt[num].limit_low = (limit & 0xFFFF);
    gdt[num].granularity = ((limit >> 16) & 0x0F);

    /* Finally, set up the granularity and access flags */
    gdt[num].granularity |= (gran & 0xF0);
    gdt[num].access = access;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/* Should be called by main. This will setup the special GDT
*  pointer, set up the entries in our GDT, and then
*  finally call GDT_Flush() in our assembler file in order
*  to tell the processor where the new GDT is and update the
*  new segment registers */
bool GDT_Install()
{
    /* Setup the GDT pointer and limit */
    gp.limit = (sizeof(struct gdt_entry) * GDT_ENTRIES) - 1;
    gp.base = (int)&gdt;

    /* Our NULL descriptor */
    GDT_Set_Gate(0, 0, 0, 0, 0);

    /* The second entry is our Code Segment. The base address
    *  is 0, the limit is 4GBytes, it uses 4KByte granularity,
    *  uses 32-bit opcodes, and is a Code Segment descriptor.
    *  Please check the table above in the tutorial in order
    *  to see exactly what each value means */
    GDT_Set_Gate(1, 0, 0xFFFFFFFF, 0x9A, 0xCF);

    /* The third entry is our Data Segment. It's EXACTLY the
    *  same as our code segment, but the descriptor type in
    *  this entry's access byte says it's a Data Segment */
    GDT_Set_Gate(2, 0, 0xFFFFFFFF, 0x92, 0xCF);

    /* The same two segments again, but for user mode (ring 3) */
    GDT_Set_Gate(3, 0, 0xFFFFFFFF, 0xFA, 0xCF);
    GDT_Set_Gate(4, 0, 0xFFFFFFFF, 0xF2, 0xCF);

    /* The TSS. Placing the I/O map past the end of the segment denies
    *  user mode access to all I/O ports */
    memset(tss, 0, sizeof(tss));
    for(uint uCpu = 0; uCpu < MAX_CPUS; uCpu++)
    {
        tss[uCpu].ss0 = KERNEL_DATA_SELECTOR;
        tss[uCpu].iomap_base = sizeof(struct tss_entry);
        GDT_Set_Gate(FIRST_TSS_ENTRY + uCpu, (uint)&tss[uCpu], sizeof(struct tss_entry) - 1, 0x89, 0x00);
    }

    /* Flush out the old GDT and install the new changes! */
    GDT_Flush();
    TSS_Flush(FIRST_TSS_SELECTOR);

    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The stack that the processor switches to when a program is interrupted or makes a system call.
void GDT_SetKernelStack(uint uStackTop)
{
    tss[GDT_CpuIndex()].esp0 = uStackTop;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GDT_InstallCpu(uint uCpu)
{
    if(uCpu < 1 || uCpu >= MAX_CPUS)
    {
        return false;
    }
    TSS_Flush(FIRST_TSS_SELECTOR + (uCpu * 8));
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
