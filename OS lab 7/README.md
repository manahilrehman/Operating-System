# Operating Systems Lab 7: User-Level Threads (ULT) vs. Kernel-Level Threads (KLT)

This repository contains the complete implementation of all 20 tasks for **Operating Systems Lab 7**, covering POSIX Kernel-Level Threads (KLT), User-Level Threads (ULT) & Coroutines, and Advanced Comparative Threading Models.

---

## Table of Contents & Tasks

### Part 1: Kernel-Level Threads (KLT) and POSIX Primitives
- **`task1.c` - Task 1: Basic POSIX Thread Lifecycle**
  - Creates, synchronizes, and cleanly terminates kernel threads via `pthread_create`, `pthread_join`, and `pthread_exit`.
- **`task2.c` - Task 2: Kernel Task ID vs. POSIX Thread Handle**
  - Inspects and contrasts internal Linux kernel thread identifiers (`syscall(SYS_gettid)`) with user-space pthread handles (`pthread_self()`).
- **`task3.c` - Task 3: Direct Low-Level Thread Creation via `clone()`**
  - Low-level thread creation using Linux `clone()` system call with explicit memory sharing flags (`CLONE_VM`, `CLONE_FS`, `CLONE_FILES`, `CLONE_SIGHAND`, `CLONE_THREAD`) and custom child stack allocation.
- **`task4.c` - Task 4: Multi-Core Hardware Parallelism & CPU Pinning**
  - Enforces thread affinity using `pthread_setaffinity_np` and `cpu_set_t` to bind worker threads directly to distinct physical CPU cores.
- **`task5.c` - Task 5: Synchronization Primitives: Futex-Based Mutex vs. Spinlock**
  - High-contention benchmark comparing blocking futex-based mutexes (`pthread_mutex_t`) against user-space busy-waiting spinlocks (`pthread_spinlock_t`).
- **`task6.c` - Task 6: Kernel Coordination via Condition Variables**
  - Synchronized bounded buffer producer-consumer queue using `pthread_cond_wait`, `pthread_cond_signal`, handling boundary conditions and avoiding spurious wakeups.
- **`task7.c` - Task 7: Thread-Specific Data & Thread-Local Storage (TLS)**
  - Implements thread isolation using compiler-level TLS (`__thread`) and POSIX dynamic keys (`pthread_key_create`, `pthread_setspecific`, `pthread_getspecific`).

### Part 2: User-Level Threads (ULT) and Coroutines
- **`task8.c` - Task 8: Cooperative Context Switching with `setjmp` / `longjmp`**
  - Demonstrates manual user-space context switching without kernel syscalls using `jmp_buf`.
- **`task9.c` - Task 9: Fiber Creation and Stack Allocation with `ucontext.h`**
  - Instantiates user-space fiber execution contexts with custom-allocated stacks using `getcontext`, `makecontext`, and `swapcontext`.
- **`task10.c` - Task 10: Round-Robin Cooperative ULT Scheduler**
  - Complete user-level green thread runtime with custom Thread Control Blocks (TCB), ready queue, and non-preemptive yield mechanism.
- **`task11.c` - Task 11: Preemptive ULT Scheduler Using POSIX Interval Timers**
  - Simulates OS hardware timer interrupts inside user space using virtual timers (`setitimer`, `ITIMER_VIRTUAL`, and `SIGVTALRM`) to preempt running fibers.
- **`task12.c` - Task 12: User-Level Mutex Primitives (Cooperative Locks)**
  - Implements non-kernel mutex primitives with user-space waiting queues and `BLOCKED` state management.
- **`task13.c` - Task 13: User-Space Producer-Consumer Pipeline**
  - Full producer-consumer coordination entirely managed within user space on a single kernel thread.

### Part 3: Comparative Analysis and Advanced Threading Models
- **`task14.c` - Task 14: Demonstrating the 1:N Blocking I/O Pitfall**
  - Empirically proves that a synchronous blocking I/O system call in one ULT suspends the entire OS process, contrasted with the 1:1 KLT model.
- **`task15.c` - Task 15: Non-Blocking User-Space I/O with Event Polling**
  - Integrates Linux `epoll` with a non-blocking asynchronous user-space scheduler loop to prevent process stalls during I/O.
- **`task16.c` - Task 16: Context Switching Latency Benchmark**
  - Quantifies round-trip context switch latency between two ULTs vs two KLTs (demonstrating the ~10-100x overhead reduction in user space).
- **`task17.c` - Task 17: Thread Creation and Scalability Limits**
  - Tests maximum concurrent thread creation limits, comparing heavy kernel stacks/limits against lightweight user-space heap-allocated fibers.
- **`task18.c` - Task 18: Multi-Core Scalability on CPU-Bound Workloads**
  - Matrix multiplication benchmark comparing compute throughput under 1:N (single-core ceiling) versus 1:1 multicore parallel speedup.
- **`task19.c` - Task 19: Implementing a Hybrid M : N Threading Runtime**
  - M:N hybrid threading engine (like Go goroutines) dispatching N lightweight user fibers over M kernel worker threads via a thread-safe work queue.
- **`task20.c` - Task 20: Asynchronous Signal Routing in ULT vs. KLT**
  - Contrasts thread-directed POSIX signal masking (`pthread_sigmask`, `sigwait`) with process-wide signal interruption in user-level thread systems.

---

## Architectural Comparison Reference (ULT vs. KLT)

| Dimension | User-Level Threads (ULT) | Kernel-Level Threads (KLT) |
|---|---|---|
| **Kernel Awareness** | Transparent to kernel | Direct kernel entity (`task_struct`) |
| **Context Switch Cost** | Minimal (≈ 5–30 ns, user registers) | Higher (≈ 1000–3000 ns, kernel trap) |
| **Multiprocessing** | Cannot run on multiple cores (1:N) | True simultaneous multicore execution |
| **Blocking System Calls** | Halts entire process without async I/O | Suspends only the issuing thread |
| **Scheduling Control** | User application defined | Kernel scheduler (e.g., Linux CFS) |
| **Memory Footprint** | Very small (≈ 2–16 KB stack per thread) | Large (typically 2–8 MB default stack) |
| **System Call Needed** | No (swaps with `swapcontext`/assembly) | Yes (`futex`, `clone`, `pthread` syscalls) |

---

## Compilation & Execution

To compile all tasks:
```bash
make all
```

To compile and run an individual task (e.g., Task 1 or Task 16):
```bash
make task1
./task1

make task16
./task16
```
