# Scheduler

How TediOS runs processes at the same time, on every CPU, without using the CPU to wait. The code is in `Core/Scheduler.cpp`, `Core/Loader.cpp` and
`Core/Smp.cpp` of the kernel.

## The idea

- **Nothing polls.** Whatever waits sleeps until something happens. A process that waits for a key, the network or a time uses no CPU.
- **Processes run at the same time**, and one in the background keeps running.
- **All CPUs are used.** This is where TediOS started: reversing SHA1 hashes is work for as many CPUs as there are.
- **The kernel stays simple.** Most of its code runs on one CPU at a time (the big kernel lock), and it is never interrupted by another thread.

Not goals: priorities, real-time guarantees, and swapping memory to disk.

## Threads

A `THREAD` is something that runs. Each has its own kernel stack, for its system calls and interrupts.

| Thread | What it does |
|---|---|
| Boot | The code that started the kernel. It runs the shell |
| Idle, one for each CPU | Halts the CPU when nothing can run |
| Network | Handles received frames, and the timers of DHCP and TCP |
| Consoles | Switches between consoles, since the video BIOS has to set the mode |
| Reaper | Frees started processes that have exited |
| Desktop input | Reads keys and the mouse while a desktop is in front |
| Processes | At least one for each |

| State | Value | Meaning |
|---|---|---|
| `THREAD_READY` | 1 | It can run, and waits for a CPU |
| `THREAD_RUNNING` | 2 | It runs |
| `THREAD_BLOCKED` | 3 | It waits for something |
| `THREAD_DEAD` | 4 | It has ended, and has to be freed |

`STACK_GUARD` is a value at the bottom of every kernel stack. The scheduler looks if it is still there, to catch a stack that was too small.

## Processes

A `PROCESS` describes a process: its address space, its threads and everything it has open. There is no limit but memory. Process 0 is the kernel.

- `SYS_PROCESS_RUN` makes a child process and waits for it. The child shares the console of its parent, and the parent frees it.
- `SYS_PROCESS_START` gives the process a console of its own, and returns. The Reaper frees both when it has ended.
- A process starts with a copy of the variables of the process that started it, in the same directory, and on the same desktop.
- Files, ports, connections and windows belong to the process, and are closed when it exits.

**How one ends.** When `ApplicationMain()` returns, a thread exits or crashes, or the process is killed, the first reason is kept and every thread is
marked and interrupted. Each ends on its way back to the process, never in the middle of a system call, so that locks and buffers of the kernel
stay whole. The last one wakes whoever waits for the process. This also works for a process that never makes a system call.

**Address spaces.** Every process has its own page tables. The kernel part is the same in all of them, with tables that are made at the start,
so that a change is seen everywhere. Each process has its application at 0x8000000000 and its heap at 0x8080000000, and the [libraries](Libraries.md) are shared. A switch only loads the address space when the
process changes.

## Waiting

A `WAITQUEUE` is the one way to wait:

```cpp
uint uSeen = Queue.uGeneration;
while(!Condition())
{
	if(Scheduler::Wait(&Queue, uSeen, uTimeout, true) != WAKE_EVENT)
	{
		break;
	}
	uSeen = Queue.uGeneration;
}
```

The queue counts its wakes. Reading the count before the condition makes `Wait()` return at once when a wake came in between, so none is ever
missed. The last parameter says whether Ctrl+C and the end of the process stop the wait.

| Result | Value | Meaning |
|---|---|---|
| `WAKE_EVENT` | 1 | `Scheduler::WakeAll()` was called for the queue. Look at the condition again |
| `WAKE_TIMEOUT` | 2 | The time is up |
| `WAKE_KILLED` | 3 | Ctrl+C, or the process is exiting |

Interrupt handlers call `WakeAll()`, and never wait. `WakeAddress()` is for `SYS_THREAD_WAITON`: many processes share a queue there, and it only wakes
the threads of one process that wait for one address. With 30 processes on 16 CPUs, waking the whole queue kept the first CPU busy with nothing else.

**MUTEX**, with `Scheduler::Lock()` or `MutexGuard`, is for code that waits while it uses something. The thread that has it can take it again.
`gStorageLock` is held by every system call for disks and files, and `gNetQuestionLock` by ping, DNS and DHCP. A process that is terminated gives its
locks back (`Scheduler::Abandon()`).

## Switching

`SwitchTo()` in `Core/Start.asm` saves the registers on the kernel stack of one thread and takes them from another. Threads only switch:

- when one waits, and
- on the way back to a process, after a system call or an interrupt.

A process that does not wait gets `TIME_SLICE` (10 ms) while others are ready. The timer marks that, and the switch happens when its interrupt returns
to the process. Kernel threads are never cut off.

**The FPU** belongs to the thread. Its registers are saved when a thread that used it is switched out, and only loaded again at its next FPU
instruction, which causes a trap (`HandleFpuTrap()`). A thread that never uses it costs nothing. If the CPU has SSE2, its registers are saved
too, with `fxsave`, and processes may use it.

## Time

The timer interrupts every millisecond. `GetTickCount()` comes from the time stamp counter of the CPU, measured against the timer at the start: Hyper-V
leaves out most interrupts while the CPU halts, so a clock that counted them ran ten times too slow. Counting is only for a CPU without that counter.

How long a thread ran is counted in microseconds, with `GetMicroseconds()`, which reads the same counter without rounding to milliseconds. A thread that
waits for other threads, like the workers of a game, runs for a fraction of a millisecond at a time: with whole milliseconds such slices were counted
as 0 or 1 depending on where the millisecond began, and the CPU usage of a process that did this came out at a quarter of the truth. The system calls
still give milliseconds, so they did not change.

**Waits that end on time** use the timer of the local APIC of the first CPU as an alarm. `Scheduler::Wait()` and `Tick()` set it for the next thread
whose time is up (`Smp::SetAlarm()`), so the thread wakes up in the right millisecond, and an idle system gets no extra interrupts. With only the
timer chip, `Sleep(1)` took 16 ms in Hyper-V. A process that drew its picture in less than a millisecond and then waited for the rest of it was much
slower than one that needed longer: Demo3D went from 290 to 985 pictures per second with the alarm. Without an APIC, the timer chip ends the waits.

`Sleep()` waits without using the CPU. `Delay()` is the loop for drivers that need a few microseconds.

## Several CPUs

The ACPI tables list the CPUs. The first one starts the others after the boot disk was made, each with an idle thread, its own TSS and the timer of its
local APIC, every 5 ms (`TIMER_PERIOD`).

**Kernel code runs on every CPU, most of it one at a time.** The big kernel lock (`Bkl` in `Locks.h`) is held by whoever is in the kernel: system calls, faults, interrupt
handlers and kernel threads. The exceptions are the calls for files and disks, which have `gStorageLock`, those for the network, which have `gNetworkLock`, the threads of the
disk cache and the network, and the handlers of the timers, the IDE channels and the network card. A thread that waits or is switched gives it back and takes it again when it runs, maybe on another CPU. Processes run their own
code without it, so they run in parallel. The lock is recursive for the CPU, so an interrupt that arrives in kernel code on the same CPU goes in again, as it
did with one CPU: turning interrupts off keeps handlers out of this CPU, and the lock keeps the other CPUs out. So a driver only needs a lock against
other CPUs if it is used without the kernel lock, see [Kernel on every CPU](Multi-CPU-Kernel-Design.md#layer-3-what-is-built).
BIOS calls only work on the first CPU: they pin the thread to it (`PinToFirstCpu()`). Device interrupts still go to the first CPU.
While a CPU waits for the lock it lets interrupts in between the tries, since the CPU that has it may wait for an answer to an interrupt (`FlushOthers()`).

**Device interrupts** come from the I/O APIC when the system has one: the timer (IRQ 0), the keyboard (IRQ 1), the IDE channels (14 and 15) and the network card
(PCI, level triggered, active low). The mouse and the rest stay with the 8259 PIC. `IoApic::Route()` sets them up after the CPUs have started, as the vectors
`0x30` + IRQ (`IRQ_IOAPIC_VECTOR`), to the first CPU.
The handlers are the same, only the end of the interrupt goes to the local APIC. For that, the task priority of the local APIC is lowered from `0xE0` to
`0x20` then, and the stubs for the vectors `0x30` to `0xEF` end whatever arrives that nobody asked for. The PIC keeps a routed IRQ masked, also after
a BIOS call put it back (`IRQ_SetRouted()`). If the timer does not arrive from the I/O APIC within 100 ms, the PIC takes it back. `IRQ_Mask()` masks the input of the I/O APIC for a routed IRQ. A network card whose interrupt never comes from the I/O APIC (it may be wired to another input) goes back to the PIC before the driver falls back to polling.

Three calls that only read a value run where the process is: `SYS_KBD_GETBREAK`, `SYS_TIME_GETTICKS` and `SYS_PROCESS_GETID`. Processes ask for
Ctrl+C in their inner loops, and that would crowd the kernel lock.

- **Two queues** of threads that are ready, with one spin lock, which also covers the wait queues, the mutexes and the states of the threads. The process queue has all threads, for every CPU. The kernel queue only has the threads that are
  pinned to the first CPU (a BIOS call).
- A process that used up its time makes way for the next thread, on any CPU.
- A CPU without work halts. A CPU that puts a thread in a queue wakes it with `APIC_WAKE_VECTOR`.
- When a thread is woken and no CPU is idle, the CPU that woke it switches at its next safe point, and a pinned thread makes the first CPU do it by an interrupt. Waiting for the next timer interrupt
  is too slow: it should come every millisecond, but Hyper-V can hold it back for 16. That kept the threads of a `WorkerPool` from running at the same time.
- The blue screen stops all with `APIC_STOP_VECTOR`.
- A CPU finds its own data (`PERCPU`) by the TSS that it has loaded.
- Page tables are changed under the kernel lock. A CPU that removes pages tells the others to forget them (`FlushOthers()`), which they answer without the kernel lock.
- During a call of the video BIOS the first CPU takes no interrupts of the others, which go on running processes.

Without ACPI tables, the APIC is not used. With one CPU, only its alarm is, see [Time](#time).

## Threads of processes

A process makes threads with `SYS_THREAD_CREATE`, on a stack that it provides. They share its address space.

`Mutex` and `Event` are in the memory of the process, and change with atomic instructions. Only a thread that has to wait calls the kernel:
`SYS_THREAD_WAITON` sleeps if a value is still the one that the process saw, and `SYS_THREAD_WAKE` wakes those that wait for that address. In other
systems this is called a futex. The kernel reads the generation of the queue before the value, so a wake between looking at the value and going to sleep ends the wait at once. A lock that
nobody waits for makes no system call.

## Consoles

Every process has a console: a text screen, a flag for Ctrl+C, and a process that gets the keys. The one in front is on the screen. The others keep
their text in memory. `Drivers/Consoles.h` has the details.

- Reading keys or the mouse waits until the console is in front. Writing text does not.
- A process in graphics mode keeps its picture. Its drawing waits while it is in the background.
- Keys that were not read yet are dropped at a switch: they were meant for the old console.
- Alt+F1 goes to the console of the first shell, `SYS_PROCESS_SHOW` to any other.
- A started process that has exited keeps its console only while that is in front, or while its host displays it.
- The log says which console text comes from.

## Measured

In Hyper-V with 4 CPUs, `hashcol zzzz` takes 60.5 seconds with one thread and 19.1 seconds with four. The shell and editing stay quick meanwhile.
Wiping a disk of 256 MB takes 3.5 seconds with DMA.

In the same VM, a picture of [Racer](../Guide/Applications.md#racer) takes 16 ms with one thread, 8 with two and 5 with four.

## Looking at it

Scroll Lock writes all threads to the [log](../Guide/Running.md#the-log): the process, the state, the system call, and what each waits for. `ps` displays
the processes, and [Task Manager](../Guide/Applications.md#taskman) how busy each CPU is. `Scheduler::IdleTime()` is the time that the idle thread of a CPU has run.

## Known limits

- The error of the last file system call is shared by all processes (`SYS_SFS_GETERROR`). Ask for it right away.
- A long operation in the kernel that does not wait holds back all other system calls.
