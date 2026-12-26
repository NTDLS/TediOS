# Scheduler

How TediOS runs processes at the same time, on every CPU, without using the CPU to wait. The code is in `Core/Scheduler.cpp`, `Core/Loader.cpp` and
`Core/Smp.cpp` of the kernel.

## The idea

- **Nothing polls.** Whatever waits sleeps until something happens. A process that waits for a key, the network or a time uses no CPU.
- **Processes run at the same time**, and one in the background keeps running.
- **All CPUs are used.** This is where TediOS started: reversing SHA1 hashes is work for as many CPUs as there are.
- **The kernel runs on all CPUs too.** Each part of it has a lock of its own. On its CPU, kernel code is never interrupted by another thread.

Not goals: priorities, real-time guarantees, and swapping memory to disk.

## Threads

A `THREAD` is something that runs. Each has its own kernel stack, for its system calls and interrupts.

| Thread | What it does |
|---|---|
| Boot | The code that started the kernel. It runs the shell |
| Idle, one for each CPU | Halts the CPU when nothing can run |
| Network | Handles received frames, and the timers of DHCP and TCP |
| Consoles | Switches between consoles, since the video BIOS has to set the mode |
| Reaper, two of them | Free started processes that have exited |
| Log | Sends the log to the serial port |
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
- Files, ports, connections and forms belong to the process, and are closed when it exits.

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
`gStorageLock` is held by every system call for disks and files, and `gNetQuestionLock` by ping, DNS and DHCP. `Locks.h` lists all of them, in their
order. A thread that is terminated gives its locks back (`Scheduler::AbandonAll()`).

## Switching

`SwitchTo()` in `Core/Start.asm` saves the registers on the kernel stack of one thread and takes them from another. Threads only switch:

- when one waits, and
- on the way back to a process, after a system call or an interrupt.

A process that does not wait gets `TIME_SLICE` (10 ms) while others are ready. The timer marks that, and the switch happens when its interrupt returns
to the process. Kernel threads are never cut off.

**The FPU** belongs to the thread. Its registers are saved when a thread that used it is switched out, and only loaded again at its next FPU
instruction, which causes a trap (`HandleFpuTrap()`). A thread that never uses it costs nothing. If the CPU has SSE2, its registers are saved
too, with `fxsave`, and processes may use it.

**The base of FS** also belongs to the thread, for [its variables](../API/Threads.md#variables-of-a-thread). `WriteThreadBase()` loads it at a switch.

## Time

The timer interrupts every millisecond. `GetTickCount()` comes from the time stamp counter of the CPU: Hyper-V
leaves out most interrupts while the CPU halts, so a clock that counted them ran ten times too slow. Counting is only for a CPU without that counter.

A virtual machine says how fast that counter is: Hyper-V in a register, VirtualBox, KVM and VMware with `cpuid`. Otherwise it comes from the loader for UEFI, or `Timer_Install()` measures it with the timer
chip. A virtual machine on a busy PC can stand still for some milliseconds meanwhile, and then the counter seems to be faster than it is: that once made every second three seconds long. So it measures
12 times for 4 ms, and takes those that agree.
The log has the result: `Timer: the time stamp counter has 3187200 counts in a millisecond`.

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

**Kernel code runs on every CPU, at the same time.** Each part has its own lock: files and disks, the network, the screen, the text of each console, the pipes, each process. A
system call takes the locks of what it uses, so two applications only wait for each other when they use the same thing. A big kernel lock (`Bkl` in `Locks.h`) is left for a few parts:
starting the kernel, BIOS calls and the clock chip. The handlers of the timers, the IDE channels, the network card, the keyboard, the mouse and the serial ports run without it.
[Kernel on every CPU](Multi-CPU-Kernel-Design.md#layer-3-what-is-built) has all of it, and the order of the locks.
BIOS calls only work on the first CPU: they pin the thread to it (`PinToFirstCpu()`). The interrupts of the ISA devices come to it
as well until the BIOS is done (`IoApic::HoldDevices()`): it uses the same disks and keyboard, and a handler on another CPU would take the answers.
While a CPU waits for the lock it lets interrupts in between the tries, since the CPU that has it may wait for an answer to an interrupt (`FlushOthers()`).

**Device interrupts** come from the I/O APIC when the system has one, and then the 8259 PIC is off. `IoApic::Route()` sets them up after the CPUs have started, as the vectors
`0x30` + IRQ (`IRQ_IOAPIC_VECTOR`). `IoApic::Spread()` then gives each one a CPU, one after the other: the PCI devices like the network card first, then the IDE channels, then the rest. The
timer stays on the first CPU. `cpuinfo` displays where they go. [Spreading the interrupts](Multi-CPU-Kernel-Design.md#spreading-the-interrupts) has the rest.
The handlers are the same, only the end of the interrupt goes to the local APIC. For that, the task priority of the local APIC is lowered from `0xE0` to
`0x20` then, and the stubs for the vectors `0x30` to `0xEF` end whatever arrives that nobody asked for. The PIC keeps a routed IRQ masked, also after
a BIOS call put it back (`IRQ_SetRouted()`). If the timer does not arrive from the I/O APIC within 100 ms, the PIC takes it back. `IRQ_Mask()` masks the input of the I/O APIC for a routed IRQ. A network card whose interrupt never comes from the I/O APIC (it may be wired to another input) goes back to the PIC before the driver falls back to polling.

Some calls only read a value, like `SYS_KBD_GETBREAK`, `SYS_TIME_GETTICKS` and `SYS_PROCESS_GETID`. They need no lock, and are not counted: processes ask for
Ctrl+C in their inner loops.

- **Two queues** of threads that are ready, with one spin lock, which also covers the wait queues, the mutexes and the states of the threads. The process queue has all threads, for every CPU. The kernel queue only has the threads that are
  pinned to the first CPU (a BIOS call).
- A process that used up its time makes way for the next thread, on any CPU.
- A CPU without work halts. A CPU that puts a thread in a queue wakes it with `APIC_WAKE_VECTOR`.
- When a thread is woken and no CPU is idle, the CPU that woke it switches at its next safe point, and a pinned thread makes the first CPU do it by an interrupt. Waiting for the next timer interrupt
  is too slow: it should come every millisecond, but Hyper-V can hold it back for 16. That kept the threads of a `WorkerPool` from running at the same time.
- The blue screen stops all with `APIC_STOP_VECTOR`.
- A CPU finds its own data (`PERCPU`) by the TSS that it has loaded.
- The page tables of a process are changed with its lock (`PROCESS::Lock`). A CPU that removes pages tells the others to forget them (`FlushOthers()`), which they answer without the kernel lock.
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

- The calls for files take turns, also for different disks: there is one lock for all of the storage.
