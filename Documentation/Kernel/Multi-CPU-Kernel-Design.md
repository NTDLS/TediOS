# Kernel on every CPU: design

Status: layers 1 and 2 are built (`Locks.h`, `Locks.cpp`, `Scheduler.cpp`). The rest is design. Today the kernel code runs on the first CPU only (see [Scheduler-Design.md](Scheduler-Design.md), "Several CPUs"). This
document describes how to let it run on all of them, and then how to spread the interrupts of the devices, which is what the I/O APIC work was
preparing. Applications already run on every CPU. Only the kernel is in the way.

## Why it is hard

Everything in the kernel is written for one CPU at a time:

- **Turning interrupts off is the lock.** `Irq_Save()`/`StopInterrupts()` (48 places) keep the other code out. On two CPUs they keep out nothing.
- **Drivers share state with their interrupt handlers** (the queues of the IDE channels, the frames of the network card, the keyboard buffer), and
  with the threads that wait for them.
- **Some things can only happen on the first CPU**: BIOS calls (real mode, the first CPU has the low memory setup), the system tick, the page table
  changes (`FlushOthers()` is only called from there).

A system call or a failure on another CPU today first moves the process to the first CPU (`MoveToFirstCpu()`), and that move is the whole of the
concurrency design.

## The approach: three layers, each one working before the next

### 1. Locks and per-CPU data (no behavior change)

- `KLOCK`: a ticket lock (fair, no starvation), `KLock_Acquire()`, which turns interrupts off and returns the flags for `KLock_Release()`.
  It remembers the owner CPU and the address of the caller, for the next point.
- **Spin watchdog:** a lock that is not free after ~1 second is a bug. The CPU that waits goes to the blue screen with the name of the lock, the owner
  CPU and the address that took it. Deadlocks then show up at once, not as a hang.
- **Lock rank:** every lock has a rank number, and taking a lock of a lower or equal rank than one you hold stops the kernel in the debug build. The
  order is fixed in one table in `Locks.h`, so it is written down.
- **Per-CPU data:** the scheduler already has one `PERCPU` for each CPU (current thread, idle thread, interrupt depth), found by the CPU number from the
  task register (`GDT_CpuIndex()`). So there is no new structure and `GS` stays as it is. It gained the interrupt counters per vector and the list of
  locks that the CPU holds.
- **Atomics:** `AtomicAdd`, `AtomicCompareExchange` with the compiler built-ins, for the counters that do not deserve a lock.

### 2. The big kernel lock: the kernel runs everywhere, one CPU at a time

One recursive lock (`BKL`), and the rule: **all kernel code runs with the BKL held**. That means system calls, interrupt handlers, kernel threads.

- A system call takes it on entry and gives it back on return, in place of `MoveToFirstCpu()`. A fault of a process does the same.
- An interrupt handler takes it. It is **recursive by CPU**: if the same CPU already holds it (an interrupt that arrived inside kernel code with
  interrupts on), the handler goes in again, exactly as it does today on one CPU. So the old rule "an interrupt can arrive anywhere interrupts are on"
  is unchanged, and so is every `Irq_Save()` region *on that CPU*. The other CPUs wait for the lock with interrupts off.
- A thread that waits (`Scheduler::Wait`, `Sleep`) gives the BKL back when it switches away, and takes it again when it comes back. The idle thread and
  process code run without it.
- **BIOS calls** stay on the first CPU: they go through a small "first CPU only" call (`RunOnFirstCpu()`, the old `MoveToFirstCpu()` that remains for
  this) and `Smp::HoldInterrupts()` stays as it is.
- The scheduler data (run queues, wait lists) gets its own lock *outside* the BKL (rank below it), since the scheduler runs when the BKL is being handed
  over.

What this buys: no more move to the first CPU for each system call (a process that calls the kernel a lot stops bouncing), and the whole kernel is
now correct when entered from any CPU. What it does not buy: speed from parallel kernel work, since there is one lock. That is by design: **it is the
smallest step that makes every later step safe**, and the debug lock checks (layer 1) already run in it.

The device interrupts could be spread at this point and be correct, but would only fight for the BKL. So the next layer comes first.

### 3. Smaller locks, subsystem by subsystem

The BKL is split, one subsystem at a time, in the order of contention. Each step is a separate, testable change, and the BKL still covers the rest:

| Order | Subsystem | Lock | Why this order |
|---|---|---|---|
| 1 | Heap and page tables | `MemLock` (+ `FlushOthers()` from any CPU) | Everything allocates, so it is the first contention |
| 2 | Console and graphics | one per virtual console | Applications that print and draw at the same time |
| 3 | Files and the disk cache | cache lock, a lock per SFS disk | Disk-heavy applications |
| 4 | IDE channels | one per channel (the queue the handler uses) | The handler takes it with interrupts off |
| 5 | Network | the stack (TCP, UDP), the card (ring) | The thread already separates the handler from the work |
| 6 | Pipes, process list, loader | per object | Last: rarely contended |

The order of the locks (outer to inner) is fixed: scheduler, process list, files, cache, disks (`IDE`), network, memory, console, with the innermost being
the memory heap and the serial log. Never the other way around.

A driver handler shares data with its thread, so the driver lock is taken **with interrupts off** (`KLock_Acquire()`) on both sides. This is the one rule drivers
get, and it is the same as today's `Irq_Save()`, only now it also keeps the other CPUs out.

## Spreading the interrupts

This is the layer the I/O APIC is for. It only makes sense after layer 3 has split the locks the handlers need.

- **Vectors per CPU:** the vector space `0x30` to `0xEF` is shared by all CPUs for the I/O APIC (one vector, one handler). A small allocator hands them out, so
  the vector says what it is (`IRQ_IOAPIC_VECTOR + IRQ` stays for the ISA ones).
- **`IoApic::SetTarget(irq, cpu)`:** masks the entry, writes the new destination (the APIC id, bits 56 to 63), and opens it. The EOI is always done on the
  CPU that took the interrupt, which is already how `Smp::EndOfInterrupt()` works. A level triggered input must be masked while the target moves.
- **Policy:** nothing clever at first.
  - the system tick and the BIOS stay on the first CPU;
  - the keyboard and the mouse go to the CPU that runs the desktop;
  - each IDE channel and the network card get a CPU round robin by `IoApic::Spread()`, at start;
  - later: move an IRQ to the CPU that was running the thread waiting for it (the one that is woken is nearly always on the CPU that took the interrupt).
- **Handlers get shorter:** the network handler already only wakes the thread. IDE and the keyboard follow the same shape: *acknowledge, wake the
  thread, end*. The work is done by the thread, which can be on any CPU. That is what keeps the locks short.
- **MSI-X for the network card (later, and the real prize):** one interrupt per receive queue, each pointed at its own CPU, no I/O APIC and no sharing.
  It needs the PCI capability list (`PCI.cpp`) and a card with queues (`E1000` has one, newer cards many), so it is a follow-up for the card driver.
- **Counters:** `CPUDATA` counts the interrupts per CPU and per vector, and a command (`cpuinfo`) shows them. It is also how the policy is tested.

## What stays on the first CPU, and why

| What | Why |
|---|---|
| BIOS calls (`BIOS.cpp`) | Real mode, the low memory setup, and the PIC vectors of the BIOS are the first CPU's |
| The system tick counter | One counter, kept by one CPU. The others only count time slices |
| Start-up and shutdown | Single threaded by nature |
| The `RunOnFirstCpu()` service | A thread of the first CPU that runs what must run there and wakes the caller |

## Testing

- Hyper-V: set the processor count of the test VM to 4 or more (`Set-VMProcessor -Count 4`), only on VMs I create, never the `TediOS` VM.
- The debug lock checks stay on in all test builds: rank, spin watchdog, "interrupts must be off here" asserts.
- Stress: several `Demo3D`, `ping` in a loop, `scandisk`, and copy of a big directory, all at once, for minutes, with serial logging on.
  A hang is a lock bug and the watchdog names it.
- Each step of layer 3 is tested alone before the next: the BKL still protects the rest, so a failure points to the step that was just made.
- Real hardware has more interrupt orderings than Hyper-V. Anything that passes here is a candidate, not proof.

## Risks

- **Lost wake-ups.** `Scheduler::Wait` with a generation counter already avoids them on one CPU; the generation must be read and compared under the same
  lock that the waker takes. Every `Wait` caller needs looking at.
- **Interrupt arrives while holding a lock on the same CPU.** The reason for `KLock_Acquire()`, and for a handler never taking a lock that code outside
  handlers takes with interrupts on.
- **Spurious wake-ups between CPUs**: `Smp::Wake()` exists, but its use today is "this CPU has work". With threads that move, the "work" is a queue
  that the other CPU takes from.
- **The heap on its own lock** is first because everything needs it, but it is also the place where a bug is most confusing. It is done with the
  allocator tests (`MemTest`) in a loop, on all CPUs.
- **Unknown unknowns**: 48 places use `Irq_Save()`, and the number of places that assume "only I run" without saying it is higher. The BKL step finds them
  *without* breaking things, because the BKL keeps the old assumption true. The lock checks list the places that touch shared data from outside it.

## Order of work

1. **Done:** `KLOCK` (ticket lock), ranks, watchdog, atomics, the per-CPU interrupt counts and the lock statistics (Scroll Lock writes both to the log, with the threads).
   The scheduler's own `SPINLOCK`s stay: a ready-queue lock is handed to the thread that runs next, which a `KLOCK` can not do.
2. **Done:** the BKL, system calls, faults and handlers on any CPU, `PinToFirstCpu()` for the BIOS (layer 2). Tested on 1 and 4 CPUs with `iostress`, `sqlstress`, `vidtest`, `ping` and the installer.
   What the build taught us, which the design above does not say:
   - **It is not a ticket lock.** The CPU that has it can wait for an answer to an interrupt (`FlushOthers()`), so a CPU that waits lets interrupts in between the tries,
     and a ticket lock would put the handler behind the code that it interrupted.
   - **Woken threads must preempt.** The old kernel queue made a woken thread run at once. In the process queue a thread that spins and yields (the `sqlstress` workers)
     starved it for a time slice at each hand-over, and the workers timed out. `Enqueue()` now makes the CPU that woke a thread switch at its next safe point.
   - **No kernel thread is tied to the first CPU anymore.** The kernel queue only holds pinned threads. The timer alarm is the first CPU's: other CPUs ask it by an interrupt
     (`APIC_ALARM_VECTOR`).
   - **The interrupts that other CPUs wait for do not take the lock:** the flush, the stop, the wake, the timers of the other CPUs.
3. Layer 3, one row of the table at a time. **Started with a measurement** (below). Nothing is split yet.
4. `IoApic::SetTarget()`, the vector allocator, the counters, the round robin policy (spreading).
5. MSI-X for the network card.

Steps 1 and 2 are the kernel rewrite proper; both leave the kernel behaving as now, but correct on any CPU. Everything after them is incremental.

## What the kernel lock costs: the first measurements (layer 3)

Scroll Lock now also lists the system calls that waited longest for the kernel lock (`SysCall_DumpStats()`). With `sqlstress`, `iostress` and `Demo3D` at once on 4
CPUs, for about 100 seconds:

| System call | Times | Waited in all | Each |
|---|---|---|---|
| `SYS_FILE_SYNC` | 1.2 million | 28 s | 23 us |
| `SYS_FILE_SEEK` | 137 thousand | 16 s | 117 us |
| `SYS_FILE_SETSIZE`, `_LOCK`, `_WRITE`, `_DELETE`, `SYS_DIR_READ`, `_READ` | 0.2 to 0.35 million each | 4 to 11 s each | 20 to 30 us |

So the waiting is all **storage**: the one workload that is almost all file calls. `Demo3D` and the console calls hardly show. This changes what the table above promises:

- A split only pays off where **different** subsystems run at once. A lock of its own for the files would make `sqlstress` no faster, since its calls then wait for each other
  instead of for the kernel lock. It would help a file copy beside a game or the network.
- The storage stack is **one piece**: `FileManager`, `SimpleFileSystem` (which keeps state for the object, like `uLastError`, not for the thread), `DiskCache`, `ATADisks` and
  `IDE`. Only the entry points can take the lock, and the callers inside the kernel (the loader, the desktop menus, boot) must take it too, or they would race with a system call
  that runs without the kernel lock. The IDE interrupt handler shares the channel with the thread, so it takes a channel lock, not the kernel lock.
- The memory manager is first in the table, and is the easy part to get wrong: its functions call each other (`ReAlloc()` calls `Alloc()` and `Free()`), so a plain lock
  around each of them deadlocks. They need an inner version without the lock.

Order that follows: (1) the memory lock with inner versions, (2) the channel lock of IDE, (3) the lock of the storage stack with all the entry points, (4) only then
the file system calls run without the kernel lock, one group at a time, starting with the ones that only read (`SEEK`, `GETSIZE`, `READ`).
