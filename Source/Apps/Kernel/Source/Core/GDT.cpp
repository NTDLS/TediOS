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
    uintptr_t base;
} __attribute__((packed));

/* The Task State Segment. 64-bit processors have no hardware task switching anymore, they only
*  read rsp0 from it: the kernel stack to switch to when an interrupt arrives in user mode */
struct tss_entry
{
    uint reserved0;
    ui64 rsp0; //The kernel stack of the thread that runs, see GDT_SetKernelStack().
    ui64 rsp1;
    ui64 rsp2;
    ui64 reserved1;
    ui64 ist[7]; //Stacks that an interrupt gate can ask for.
    ui64 reserved2;
    ushort reserved3;
    ushort iomap_base;
} __attribute__((packed));

/* Our GDT: the null entry, 5 segments and a TSS for each CPU. Then our special GDT pointer */
#define FIRST_TSS_ENTRY (FIRST_TSS_SELECTOR / 8)
#define GDT_ENTRIES (FIRST_TSS_ENTRY + (MAX_CPUS * TSS_SELECTORS / 8))
struct gdt_entry gdt[GDT_ENTRIES];
struct gdt_ptr gp;

static struct tss_entry tss[MAX_CPUS];
static SYSCALLSTACK gSysCallStacks[MAX_CPUS];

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

/* Setup the TSS of a CPU. Its address has 64 bits: the upper half is in the next entry */
static void SetTss(uint uCpu)
{
    const int iEntry = FIRST_TSS_ENTRY + (uCpu * TSS_SELECTORS / 8);
    const uintptr_t uBase = (uintptr_t)&tss[uCpu];
    GDT_Set_Gate(iEntry, (uint)uBase, sizeof(struct tss_entry) - 1, 0x89, 0x00);
    const uint uHigh = (uint)((ui64)uBase >> 32);
    memset(&gdt[iEntry + 1], 0, sizeof(struct gdt_entry));
    gdt[iEntry + 1].limit_low = uHigh & 0xFFFF;
    gdt[iEntry + 1].base_low = uHigh >> 16;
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
    gp.base = (uintptr_t)&gdt;

    /* Our NULL descriptor */
    GDT_Set_Gate(0, 0, 0, 0, 0);

    /* The second entry is our Code Segment. 0x20 in the last
    *  value makes it 64-bit code. The processor then ignores the
    *  base address and the limit, all of the memory can be used */
    GDT_Set_Gate(1, 0, 0xFFFFFFFF, 0x9A, 0xAF);

    /* The third entry is our Data Segment, from 0 to 4 GB in
    *  pages of 4 KB. 64-bit code ignores that too */
    GDT_Set_Gate(2, 0, 0xFFFFFFFF, 0x92, 0xCF);

    /* For user mode (ring 3): the place of 32-bit code, which stays empty, data, and code */
    GDT_Set_Gate(3, 0, 0, 0, 0);
    GDT_Set_Gate(4, 0, 0xFFFFFFFF, 0xF2, 0xCF);
    GDT_Set_Gate(5, 0, 0xFFFFFFFF, 0xFA, 0xAF);

    /* The TSS. Placing the I/O map past the end of the segment denies
    *  user mode access to all I/O ports */
    memset(tss, 0, sizeof(tss));
    for(uint uCpu = 0; uCpu < MAX_CPUS; uCpu++)
    {
        tss[uCpu].iomap_base = sizeof(struct tss_entry);
        SetTss(uCpu);
    }

    /* Flush out the old GDT and install the new changes! */
    GDT_Flush();
    TSS_Flush(FIRST_TSS_SELECTOR);

    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The stack that the processor switches to when a process is interrupted or makes a system call.
void GDT_SetKernelStack(uintptr_t uStackTop)
{
    const uint uCpu = GDT_CpuIndex();
    tss[uCpu].rsp0 = uStackTop;
    gSysCallStacks[uCpu].uKernelStack = uStackTop;
}

SYSCALLSTACK *GDT_SysCallStack(void)
{
    return &gSysCallStacks[GDT_CpuIndex()];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GDT_InstallCpu(uint uCpu)
{
    if(uCpu < 1 || uCpu >= MAX_CPUS)
    {
        return false;
    }
    TSS_Flush(FIRST_TSS_SELECTOR + (uCpu * TSS_SELECTORS));
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
