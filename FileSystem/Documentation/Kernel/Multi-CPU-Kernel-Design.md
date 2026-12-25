# Kernel on every CPU: design

Status: all three layers are built, see "Layer 3: what is built". No system call has the big kernel lock anymore. The interrupts of the devices are spread over the CPUs. MSI-X is design. Before this, the
kernel code ran on the first CPU only. This document describes how to let it run on all of them, and then how to spread the interrupts of the devices, which is
what the I/O APIC work was preparing. "Why it is hard" is about the kernel as it was then.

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
| 1 | **Done:** heap | `gMemoryLock`, and `PROCESS::Lock` for the page tables | Everything allocates, so it is the first contention |
| 2 | **Done:** console, graphics, desktop and input | one per console for its text, `gDisplayLock` for the screen | Applications that print and draw at the same time |
| 3 | **Done:** files, the disk cache and the disk drivers | one for all of it: `gStorageLock` | Disk-heavy applications |
| 4 | **Done:** the IDE handler | none needed, see below | It runs without the BKL |
| 5 | **Done:** network | one for all of it: `gNetworkLock` | The thread already separates the handler from the work |
| 6 | **Done:** pipes, process list, loader | `gPipesLock`, one `KLOCK` for the list, one lock per process | Last: rarely contended |

The order of the locks (outer to inner) is fixed, and is in `Locks.h`. Never the other way around. See [The order of the locks](#the-order-of-the-locks).

A driver handler shares data with its thread, so the driver lock is taken **with interrupts off** (`KLock_Acquire()`) on both sides. This is the one rule drivers
get, and it is the same as today's `Irq_Save()`, only now it also keeps the other CPUs out.

## Spreading the interrupts

This is the layer the I/O APIC is for. It only makes sense after layer 3 has split the locks the handlers need.

Built, except for MSI-X:

- **Every CPU takes device interrupts:** the vectors `0x30` to `0xEF`. Each has one handler, for all CPUs. `IRQ_IOAPIC_VECTOR + IRQ` are the ISA and PCI ones, and `IRQ_AllocateVector()` gives out those
  from `0x40`, for a device that sends its interrupts itself. The VMBus is the first.
- **`IoApic::SetTarget(irq, cpu)`** writes the new destination and nothing else. It is alone in the upper half of the entry, so that is one write. The input is not masked for it, as an earlier version of this
  document wanted: an edge triggered interrupt that comes while it is masked is lost. The end of the interrupt is done on the CPU that took it. One that is on its way still arrives on the old CPU, so for a moment
  a handler can run on two.
- **`IoApic::Spread()`** at the end of the start: round robin, starting with the second CPU. The PCI devices come first, then the IDE channels, then the keyboard, the mouse and the rest. The timer stays on the first CPU.
  An IRQ that is routed later, like that of a serial port, gets the next CPU.
- **BIOS calls** (`IoApic::HoldDevices()`): the BIOS uses the same disks and keyboard, with interrupts of the first CPU held back. A handler on another CPU would take its answers. So the ISA interrupts all
  go to the first CPU meanwhile, where they wait. One that was already on its way to another CPU waits there (`EnterHandler()` in `IRQ.cpp`).
- **`cpuinfo`** displays the interrupts of each CPU. `cpuinfo /shuffle 60` moves all of them every 5 ms, which is how this is tested.
- Later: move an IRQ to the CPU that was running the thread waiting for it (the one that is woken is nearly always on the CPU that took the interrupt).

Two older faults came out while this was built:

- **The network card interrupted once, and never again.** The handler masked the input of the I/O APIC, and Hyper-V does not see the end of a level triggered interrupt whose input is masked. Every frame waited for
  the look of the thread each 100 ms. Now the card itself is told to be silent (`DisableInterrupts()`), and a ping takes less than 1 ms instead of up to 100.
- **The VMBus did not connect with more than one CPU.** Its registers are of one CPU, and its thread ran on any. It is pinned to the first now.

Tested in Hyper-V with 1, 2, 4 and 8 CPUs, with `cpuinfo /shuffle` moving everything up to 60,000 times meanwhile: `procstress`, `sqlstress`, `iostress`, `demo3d`, typing, changes of the video mode (BIOS calls),
connections to `webserv`, a blue screen, and the CD. With 4 CPUs, before and after:

| | Before | After |
|---|---|---|
| Ping to the host | up to 100 ms | less than 1 ms |
| Requests that `webserv` answered in a minute, under load | 440 | 565 |
| Transactions of `sqlstress bank 50 2 2`, with `iostress` and `demo3d` | 297 to 389 | 424 to 451 |
| Writing over a cached file in pieces of 4 KB, in the same runs | 17.6 MB/s | 12.3 MB/s |
| The same with nothing else running | 18.1 MB/s | 18.0 MB/s |

Random reads vary too much between runs to say anything (3,400 to 38,000 per second with the same kernel).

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
3. **Done:** layer 3, one row of the table at a time (below).
4. **Done:** `IoApic::SetTarget()`, the vector allocator, the counters, the round robin policy, see "Spreading the interrupts".
5. MSI-X for the network card.

Steps 1 and 2 are the kernel rewrite proper; both leave the kernel behaving as now, but correct on any CPU. Everything after them is incremental.

## Layer 3: what is built

### What the kernel lock cost

Scroll Lock lists the system calls that waited longest for their lock (`SysCall_DumpStats()`). With only the kernel lock, `sqlstress`, `iostress` and `Demo3D` at once on
4 CPUs, for about 100 seconds, waited 92 seconds in all, added up over the threads:

| System call | Times | Waited in all | Each |
|---|---|---|---|
| 81 `SYS_FILE_LOCK` | 1,218,935 | 28.1 s | 23 us |
| 71 `SYS_FILE_WRITE` | 137,445 | 16.2 s | 117 us |
| 72 `SYS_FILE_SEEK` | 349,802 | 11.3 s | 32 us |
| 80 `SYS_FILE_GETSIZE` | 294,215 | 9.0 s | 30 us |
| 70 `SYS_FILE_READ` | 288,093 | 8.7 s | 30 us |
| 74 `SYS_FILE_GETINFO` | 215,965 | 4.7 s | 21 us |
| 83 `SYS_FILE_WAITUNLOCK` | 199,364 | 4.4 s | 22 us |

The numbers of the calls start at 1 (`SYS_MEM_GROWHEAP`). Nearly all of the waiting was for files, so these came first.

### The scheduler has one lock, and needs no other

`Scheduler::Wait()` used to put the thread in the wait queue, give the lock of that queue back, and only then stop the thread. The kernel lock hid the gap: without it, a
wake on another CPU in between would be lost. Now one lock, `gSchedulerLock`, covers the ready queues, all wait queues, the states of the threads, the alarm and the
mutexes. The thread that stops takes it, and the one that runs next gives it back. So a waker sees a thread that runs, or one that has stopped, and nothing between.

- `Wait()` also looks if the process was killed. Before, a kill that came just before the wait only had effect at its end.
- `FreeThread()` takes the lock, which waits until the CPU that ran the thread last has left its stack.
- The timers, the alarm and the wake interrupts do not take the kernel lock anymore.

**A `MUTEX` tries for up to 50 us before it stops the thread.** The first version stopped it at once, and handed the mutex to the thread that waited the longest. That is fair,
and halved `sqlstress`: every change of owner had to wake a halted CPU. Now a free mutex goes to whoever asks first, and `Unlock()` wakes one thread at a time. A thread
gets the mutex handed over in two cases: it has waited for 2 ms, or it was woken and lost to an owner that sleeps, which means that it waits for a disk. Without the second case, each piece of a
file took 2 ms next to an application that uses the disk all the time.

### Memory

`gMemoryLock` is a `KLOCK` around the page attributes. Clearing and copying memory happens outside of it. `Free()` and `ReAlloc()` have inner functions, which return the error
instead of showing the blue screen with the lock held.

**The page tables of a process are only changed with its lock** (`PROCESS::Lock`), but the system calls read them without it, to check the pointers of the process. `Paging.cpp` lists why that works. Two places had to change:

- `Paging_GrowHeap()` publishes the new end of the heap once all pages are there, and `IsProcessRange()` refuses what is above the end.
- Destroying or resizing a window frees its pixels, and a file call of another thread can be reading a picture to them. These two calls take `gStorageLock` first, if the
  process has other threads.

### Storage

The system calls from `SYS_ATA_GETCHANNELCOUNT` to `SYS_DIR_READ` have `gStorageLock` and not the kernel lock. The storage stack is one piece, with one lock: calls for files still wait for
each other, but nothing else waits for them. The thread of the disk cache runs without the kernel lock too. What these calls use outside of the storage:

| What | How |
|---|---|
| Memory, threads, waiting | Their own locks |
| The clock, the BIOS calls | Take the kernel lock for that moment |
| The serial log, growing the stack, a process that crashes | Their own locks |
| The IDE handler | Runs without the kernel lock. It reads the status, counts and wakes, and the thread looks again after a wake, so there is nothing to lock |

**The blue screen takes no locks** (`Locks_Panic()`): the CPUs that it stopped can have some.

### Network

No system call of the network has the kernel lock. At first all of them and the network thread had `gNetworkLock`. Now that is only for what is not TCP, and TCP has a
[lane for each CPU](Networking.md#lanes), each with a lock of its own. `WaitPoll()` and `WaitSocket()` give the lock back while they wait. They read the generation of the queue before that, so
they can not miss a wake.

- **Only `Network::LockAll()` has the locks of several lanes**, in their order. The memory of a window can only go away with all of them, because a system call of any lane could be using it.

- **Ping, DNS and DHCP** also have `gNetQuestionLock`, and take it first. The other way around, a call that waits for its answer and one that waits for its turn would block each other.
- **The handler of the card** runs without the kernel lock. It tells the card to be silent and wakes the thread. The registers of the I/O APIC and the masks of the PIC have a spin lock.
- **After each wait, everything is checked again.** Another thread of the process can have closed the connection, and the socket can belong to another process by then: `uUse` tells them
  apart. And a buffer in the pixels of a window can be gone. Both were possible before, too.

Tested on 1, 2, 4 and 8 CPUs: 12 connections at once to `webserv` for a minute, some of them cut off, with `iostress`, `ping` and `fetch` over the loopback at the same time. Every answer that arrived was
complete and right. About one in ten connections timed out, with the old kernel as well. The cause was the driver of the Tulip card: it had room for 16 received frames, and the ones that found it full were
lost, among them all requests for the connections that failed. With room for 256, none failed, and in a minute the server answered 440 requests instead of 190.

With the lanes, `netstress` makes connections of the system to itself. In 20 seconds it moved 1.8 GB on one CPU, 4.0 GB on 4 and 6.6 GB on 8, and made 20,000, 48,000 and 71,000 connections, all of them
right. It found what the tests before it did not: lost segments made a connection wait for seconds, a window that opened again could go unnoticed, and closed connections kept their buffers until the memory
was full. [How fast the network card is](HyperV.md#how-fast-it-is).

### Console, graphics, desktop and input

| Lock | For |
|---|---|
| `gDisplayLock` | The screen, which console is in front, the table of consoles, the desktops and windows, and `RemoteScreen` |
| `TextConsole::Lock`, one for each console | Its text and cursor. An application that prints does not wait for one that draws |
| `gInputLock`, a `KLOCK` | What the interrupts of the keyboard and the mouse share with the threads |
| `gChangedLock`, a `KLOCK` | The parts of the screen that Hyper-V still has to be told about, see `SyntheticVideo.cpp` |
| `gEventLock`, a `KLOCK` | The queues of window events. A console tells its host about new text, with only the lock of the text |

- **A console that is in front stays there while its text is written:** the switch takes the lock of the text too, before it moves the text out of the video memory.
- **CTRL+C is not done in the interrupt.** It wakes the thread "Consoles", which marks the console and interrupts the process that has the keys, and also the ones that run it. Only
  the first of them was interrupted at first: the `Sleep()` of a parent then went on to its end.
- **Scroll Lock** writes the threads to the log after the handler gave its lock back.

### Processes, pipes and the loader

- `gProcessLock`, a `KLOCK`, covers the list of processes, their threads, how they end and who waits for them. It is held for a moment only.
- `PROCESS::Lock` covers the page tables, the variables and the directory of one process.
- `gPipesLock` covers the pipes. A thread gives it back while it waits for text, and never kills a process with it.
- **A process that ends is freed once.** `Unlink()` takes it out of the list, and only the thread that did that frees it. Two threads do this work ("Reaper"), and they take the oldest process
  first. With one thread that took the newest first, processes that had ended stayed for as long as new ones kept coming: in one test a parent waited for more than 20 seconds for the end of a pipe.
- **Memory that goes away during a system call.** The kernel checks a pointer, and another thread of the process can free that memory before it is used. That stopped the whole system. Now such a
  page fault crashes only the process ("A system call used memory that the process has freed"), and its locks are given back. If the CPU has a `KLOCK` or is in an interrupt handler, it is still the
  blue screen.

### The serial log

A character takes 87 us at 115,200 bits per second, and the kernel used to wait for each one, with its lock. Now the text goes to a buffer of 64 KB, and the thread "Log" sends it.
One spin lock covers the buffer and the ports, inside of all other locks, so any code can write to the log.

- When the buffer is full, whoever writes sends until there is room. So nothing is lost, and an application that prints without end runs at the speed of the port.
- The blue screen sends what is in the buffer first. So do a restart and turning off.

### The order of the locks

Outer first. A thread that has one can only take those below it:

1. `gNetQuestionLock`
2. `gStorageLock`
3. `gNetworkLock`
4. `NETLANE::Lock`, several only in the order of the lanes
5. `gDeviceLock`, for the driver of a network card
6. `gDisplayLock`
7. `TextConsole::Lock`
8. `gPipesLock`
9. `PROCESS::Lock`
10. The kernel lock
11. The `KLOCK`s, by their rank: processes, input, events, network, memory
12. The lock of the serial ports
13. The scheduler's lock

A thread that has the kernel lock may still ask for a `MUTEX` (1 to 9), because it gives the kernel lock back while it waits. Taking the kernel lock with a `KLOCK` held stops the kernel with a message.

### What is left of the kernel lock

Starting the kernel, the BIOS calls, the clock chip, the threads for the power button and the VMBus, `Smp::FlushOthers()`, and the interrupt handlers of devices that did not ask to run without it. No system call takes
it for all of its work.

### How it is tested

[`procstress`](../Guide/Running.md#applications-that-test-tedios) was made for this step. It starts, kills and crashes processes in every way there is, from many threads at once, with pipes, hosted consoles, CTRL+C and windows. It checks
every result, and at the end that no process and no memory is left.

In Hyper-V, on 1, 2, 4 and 8 CPUs:

- `procstress` ran in the shell and in a window of the desktop, and for 90 seconds together with `iostress`, `sqlstress` with killed workers, `Demo3D` and `ping`: about 14,000 tests on 2 CPUs, and 10,000 on 8.
- All of `sqlstress` on 4 CPUs, and the network test above.
- The blue screen, from the shell and from the desktop, with other applications running.
- Starting from the CD.

Not tested: a real PC, other network cards than the Tulip, and an application that opens a serial port.

The load of the table below, on 4 CPUs, for the kernel with only the kernel lock and for this one, three runs of each:

| | Only the kernel lock | All locks |
|---|---|---|
| Transactions of `sqlstress` in 50 s | 313 to 427 | 401 to 452 |
| Longest transaction | 5.0 to 7.6 s | 2.5 to 2.9 s |
| Writing new files in pieces of 4 KB, with the write cache | 5.6 to 7.2 MB/s | 10.9 to 11.3 MB/s |
| Reading in pieces of 64 KB, without the write cache | 18 to 37 MB/s | 14 to 21 MB/s |

### What the first steps brought

This is from the step that split the storage and the network. `sqlstress bank`, `iostress` and `Demo3D` at once, on 4 CPUs in Hyper-V, three runs of each kernel in turn:

| | Only the kernel lock | With that step |
|---|---|---|
| Transactions of `sqlstress` in 50 s | 281 to 379 | 370 to 399 |
| Longest transaction | 4.4 to 10.1 s | 2.2 to 4.5 s |
| Reading in pieces of 64 KB, with the write cache | 91 to 321 MB/s | 215 to 410 MB/s |
| Random reads, with the write cache | 1,629 to 3,876 per second | 7,686 to 26,716 per second |
| Reading in pieces of 64 KB, without the write cache | 32 to 39 MB/s | 14 to 16 MB/s |

The last line is the price of taking turns: without the cache, each piece holds `gStorageLock` while the disk works, and the other applications come in between. The way out is
to not hold the lock while the disk works, which needs a lock for each disk and each file instead of the one for all.

**A disk command that takes too long** does not turn DMA off anymore. That happened in one test, with three virtual machines on one disk, and the cause was not found. The driver now
waits for up to 10 seconds, looks at the drive once more before it gives up, logs what it saw, and only stays with programmed I/O after three failures in a row.
