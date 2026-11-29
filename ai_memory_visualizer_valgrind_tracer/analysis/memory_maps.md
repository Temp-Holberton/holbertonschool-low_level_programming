# Task 0: AI Memory Visualizer & Valgrind Verification

## 1. Overview & Programs Analyzed

This document externalizes the runtime memory state (stack frames, heap allocations, pointer aliasing, and object lifetimes) for the C programs in `programs/`, cross-checked against real execution addresses and Valgrind Memcheck diagnostics:

1. **`programs/stack_example.c` (Mandatory):** Demonstrates stack frame allocation, downward stack growth during recursion (`walk_stack` depth `0` to `3`), nested helper frames (`dump_frame`), and automatic stack frame reclamation on return.
2. **`programs/heap_example.c` (Optional for Task 0 / Mandatory for Tracer):** Demonstrates two-level heap ownership (`Person` struct + `name` string buffer) and contrasts complete deallocation (`bob`) against partial deallocation (`person_free_partial(alice)` leaking 6 bytes).
3. **`programs/aliasing_example.c` (Mandatory):** Demonstrates pointer aliasing (`b = a`), ownership transfer confusion, dangling pointers after `free(a)`, and deterministic Use-After-Free (UAF) invalid reads and writes via `b`.

*(Note: `programs/crash_example.c` was also executed under Valgrind to capture baseline diagnostics; its full Valgrind output is recorded in Section 6.4.)*

---

## 2. Program 1: `stack_example.c` — Recursion & Stack Frames

### 2.1 Runtime Stack Layout (Downward Growth: High → Low Addresses)

```text
HIGH ADDRESSES
┌─────────────────────────────────────────────────────────────────────────┐
│ Frame: walk_stack(depth=0, max_depth=3)                                 │
│   &marker = 0x1fff000024  |  marker = 0                                 │
├─────────────────────────────────────────────────────────────────────────┤
│ Frame: walk_stack(depth=1, max_depth=3)                      (-0x30 B)  │
│   &marker = 0x1ffefffff4  |  marker = 10                                │
├─────────────────────────────────────────────────────────────────────────┤
│ Frame: walk_stack(depth=2, max_depth=3)                      (-0x30 B)  │
│   &marker = 0x1ffeffffc4  |  marker = 20                                │
├─────────────────────────────────────────────────────────────────────────┤
│ Frame: walk_stack(depth=3, max_depth=3) [Base Case]          (-0x30 B)  │
│   &marker = 0x1ffeffff94  |  marker = 30                                │
├┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┤
│ Transient Frame: dump_frame("enter"/"exit", depth=3)                    │
│   &local_int = 0x1ffeffff44 (103)  |  p_local = 0x1ffeffff44            │
│   local_buf  = 0x1ffeffff50 ("D")  |  (Popped immediately on return)    │
└─────────────────────────────────────────────────────────────────────────┘
LOW ADDRESSES
```

### 2.2 Step-by-Step Execution & Memory State

1. **Program Entry (`main`):**
   * `main` receives its stack frame (`return address`, saved base pointer). No heap memory is requested by user code (`printf` lazily allocates a 1,024-byte `stdout` buffer inside `glibc` on first output and frees it cleanly at exit).
2. **Recursive Descent (`walk_stack(depth, max_depth)` for `depth = 0, 1, 2, 3`):**
   * Each recursive invocation allocates a **distinct stack frame** at a lower virtual memory address (x86-64 stacks grow downward toward lower addresses).
   * Inside each `walk_stack` frame, `int marker = depth * 10;` lives at a unique stack address (`0x30` = `48` bytes apart per recursion level):
     * `depth = 0`: `&marker = 0x1fff000024`, `marker = 0`
     * `depth = 1`: `&marker = 0x1ffefffff4`, `marker = 10`
     * `depth = 2`: `&marker = 0x1ffeffffc4`, `marker = 20`
     * `depth = 3`: `&marker = 0x1ffeffff94`, `marker = 30`
3. **Nested Helper Call (`dump_frame("enter", depth)`):**
   * At each depth, `dump_frame` pushes a temporary frame below the active `walk_stack` frame containing:
     * `int local_int = 100 + depth` (4 bytes)
     * `char local_buf[16]` (16-byte array on stack)
     * `int *p_local = &local_int` (8-byte pointer storing the stack address of `local_int` within the *same* `dump_frame` activation)
   * When `dump_frame("enter", depth)` returns, its stack frame is popped (reclaimed) before `walk_stack(depth + 1, max_depth)` runs.
4. **Stack Unwinding (`[exit] depth = 3` back to `depth = 0`):**
   * After `depth = 3` reaches the base case (`depth < max_depth` is false), each `walk_stack` frame calls `dump_frame("exit", depth)`.
   * Because each `walk_stack` activation retained its own frame on the call stack while waiting for deeper calls to return, `marker` still holds its exact per-depth value (`30`, `20`, `10`, `0`) at its original address, and `dump_frame("exit", depth)` reuses the same relative stack slot below that frame (`&local_int = 0x1ffeffff44` at `depth=3`, `0x1ffeffff74` at `depth=2`, `0x1ffeffffa4` at `depth=1`, `0x1ffeffffd4` at `depth=0`).
   * Once `walk_stack(0, 3)` returns to `main`, all recursive frames have been popped and their local variables' lifetimes have ended.

### 2.3 Object Lifetimes Summary (`stack_example.c`)

| Variable | Storage Region | Frame Owner | Lifetime Start | Lifetime End |
| :--- | :--- | :--- | :--- | :--- |
| `depth`, `max_depth`, `marker` | Stack | `walk_stack` (per call) | Entry into `walk_stack(depth, ...)` | Return from that specific `walk_stack` call |
| `local_int`, `local_buf[16]`, `p_local` | Stack | `dump_frame` (per call) | Entry into `dump_frame` | Immediate return from `dump_frame` |

---

## 3. Program 2: `heap_example.c` — Dynamic Allocations & Ownership

### 3.1 Runtime Stack vs. Heap Ownership Diagram

```text
STACK (main frame)                  HEAP (Dynamic Allocations)
──────────────────                  ──────────────────────────────────────────────────────────
┌───────────────────┐               ┌───────────────────────────┐   ┌────────────────────────┐
│ Person *alice     │──────────────>│ Person @ 0x4a8c480 (16 B) │   │ char[6] @ 0x4a8c4d0    │
│   0x4a8c480       │               │  name = 0x4a8c4d0         │─X─│  "Alice\0" (6 bytes)     │
└───────────────────┘               │  age  = 30 (+ 4B pad)     │   │  DEFINITELY LOST (Leak!) │
                                    │  [FREED first -> link cut]│   └────────────────────────┘
                                    └───────────────────────────┘

┌───────────────────┐               ┌───────────────────────────┐   ┌────────────────────────┐
│ Person *bob       │──────────────>│ Person @ 0x4a8c520 (16 B) │──>│ char[4] @ 0x4a8c570    │
│   0x4a8c520       │               │  name = 0x4a8c570         │   │  "Bob\0" (4 bytes)       │
└───────────────────┘               │  age  = 41 (+ 4B pad)     │   │  [1. free(bob->name)]   │
                                    │  [2. free(bob) - Clean!]  │   └────────────────────────┘
                                    └───────────────────────────┘
```

### 3.2 Step-by-Step Execution & Memory State

1. **`alice = person_new("Alice", 30);` (`heap_example.c:50`):**
   * Stack frame of `main` holds `Person *alice` (8 bytes).
   * `person_new` makes **two separate `malloc` calls** on the heap:
     1. `p = malloc(sizeof(Person))` -> allocates **16 bytes** on x86-64 (`8` bytes for `char *name` + `4` bytes for `int age` + `4` bytes alignment padding) at `0x4a8c480`.
     2. `p->name = malloc(len + 1)` -> allocates **6 bytes** (`"Alice\0"`) at `0x4a8c4d0`.
   * Ownership rule: `alice` owns **both** heap blocks (`0x4a8c480` and `0x4a8c4d0`).
2. **`bob = person_new("Bob", 41);` (`heap_example.c:51`):**
   * Stack frame of `main` holds `Person *bob` (8 bytes).
   * `person_new` allocates:
     1. `Person` struct (**16 bytes**) at `0x4a8c520`.
     2. `p->name` (**4 bytes**, `"Bob\0"`) at `0x4a8c570`.
   * Ownership rule: `bob` owns **both** heap blocks (`0x4a8c520` and `0x4a8c570`).
3. **Correct Deallocation of `bob` (`heap_example.c:65-66`):**
   * `free(bob->name);` releases the 4-byte buffer at `0x4a8c570` **first**, while `bob` is still valid and `bob->name` is still readable.
   * `free(bob);` then releases the 16-byte `Person` struct at `0x4a8c520`. Zero bytes leaked from `bob`.
4. **Faulty Partial Deallocation of `alice` (`heap_example.c:68`):**
   * `person_free_partial(alice)` executes `free(p);`, freeing the 16-byte `Person` struct at `0x4a8c480` **without first freeing `alice->name` (`0x4a8c4d0`)**.
   * Once `0x4a8c480` is freed, the only pointer to `0x4a8c4d0` (`alice->name`) is destroyed/inaccessible. The 6-byte heap block at `0x4a8c4d0` remains allocated until process exit with no live pointer referencing it -> **6 bytes definitely lost**.

---

## 4. Program 3: `aliasing_example.c` — Aliasing, Dangling Pointers & Use-After-Free

### 4.1 Runtime Aliasing & Use-After-Free Timeline

```text
PHASE 1 (Lines 30–36): Aliasing — Both Pointers Share 0x4a8c480 (Valid Lifetime)
  Stack: a = 0x4a8c480 ──┐     Heap @ 0x4a8c480 (20 bytes = 5 × sizeof(int)) [ALLOCATED]
                         ├───> ┌─────────┬─────────┬─────────┬─────────┬─────────┐
  Stack: b = 0x4a8c480 ──┘     │ [0] = 0 │ [1] =11 │ [2] =22 │ [3] =33 │ [4] =44 │
                               └─────────┴─────────┴─────────┴─────────┴─────────┘
                               0x4a8c480 +4        +8        +12       +16

PHASE 2 (Lines 38–45): free(a) Ends Lifetime — b Dangles & Triggers 3 Valgrind Errors
  Stack: a = 0x4a8c480 (dangling)   Heap @ 0x4a8c480 (20 bytes) [FREE'D at line 38]
  Stack: b = 0x4a8c480 (DANGLING) ──X─> [2] (+8 B):  Invalid read of size 4  (line 42)
                                    ──X─> [3] (+12 B): Invalid write of size 4 (line 44)
                                    ──X─> [3] (+12 B): Invalid read of size 4  (line 45)
```

### 4.2 Step-by-Step Execution & Memory State

1. **Allocation (`a = make_numbers(n);`, `n = 5`):**
   * `make_numbers` allocates `5 * sizeof(int) = 20` bytes on the heap at `0x4a8c480` and initializes `[0, 11, 22, 33, 44]`.
   * Stack variable `a` in `main` stores `0x4a8c480`.
2. **Pointer Aliasing (`b = a;`, `aliasing_example.c:34`):**
   * Copies the address `0x4a8c480` from `a` into stack variable `b`.
   * **No new heap memory is allocated.** Both `a` and `b` are aliases pointing to the exact same 20-byte heap object (`0x4a8c480`–`0x4a8c493`). Reading `a[2]` or `b[2]` accesses offset `+8` (`0x4a8c488`), yielding `22`.
3. **Deallocation via First Alias (`free(a);`, `aliasing_example.c:38`):**
   * `free(a)` ends the lifetime of the entire 20-byte heap block at `0x4a8c480`.
   * Crucially, `free(a)` only receives the pointer *value* `0x4a8c480`; C has no mechanism to automatically zero out `a` or any alias `b`. Both `a` and `b` are now **dangling pointers** holding an address whose heap lifetime has ended.
4. **Use-After-Free Read (`b[2]`, `aliasing_example.c:42`):**
   * Dereferencing `b[2]` reads 4 bytes from `0x4a8c480 + 2 * 4 = 0x4a8c488` (`8 bytes inside a block of size 20 free'd`).
   * Even though `printf` still prints `22` because the freed chunk's bytes have not yet been overwritten by `malloc` metadata or another allocation, this is **Undefined Behavior (Use-After-Free)** and triggers Valgrind's first `Invalid read of size 4`.
5. **Use-After-Free Write & Second Read (`b[3] = 1234;` and `b[3]`, `aliasing_example.c:44-45`):**
   * Writing `b[3] = 1234` mutates 4 bytes at `0x4a8c48c` (`12 bytes inside a block of size 20 free'd`), corrupting freed heap memory -> Valgrind reports `Invalid write of size 4`.
   * Reading `b[3]` on line 45 reads back from `0x4a8c48c` -> Valgrind reports a second `Invalid read of size 4` (`3 errors from 3 contexts`).

---

## 5. Critical Review of AI-Generated Memory Explanations (Errors Caught & Corrected)

During initial AI-assisted analysis of these programs, **three specific inaccuracies/omissions** appeared in the raw AI output and were corrected using runtime addresses and Valgrind Memcheck output:

### Misconception 1: Claiming `dump_frame` and `walk_stack` Variables Share One Combined Stack Frame
* **What the AI initially claimed:** *"When `walk_stack` calls `dump_frame`, `local_int` and `marker` sit inside the same recursion stack frame for that depth."*
* **Why it was wrong:** `dump_frame` is a separate function call (`call dump_frame`), so it pushes its **own stack frame** below `walk_stack`'s frame and pops that frame as soon as `dump_frame` returns—*before* the recursive call `walk_stack(depth + 1, max_depth)` happens.
* **How it was corrected:** Verified from the runtime addresses at `depth = 0`: `walk_stack`'s `marker` is at `0x1fff000024`, whereas `dump_frame`'s `local_int` is `0x50` bytes lower at `0x1ffeffffd4`, and `walk_stack(1, 3)`'s `marker` is placed in between at `0x1ffefffff4`—proving `dump_frame`'s frame was popped before `walk_stack(1, 3)` was pushed.

### Misconception 2: Assuming `sizeof(Person)` Is 12 Bytes Without Alignment Padding
* **What the AI initially claimed:** *"Each `Person` struct allocates `8 + 4 = 12` bytes on the heap."*
* **Why it was wrong:** On 64-bit Linux (x86-64 System V ABI), `Person` contains a `char *name` (8-byte alignment requirement) followed by `int age` (4 bytes). The compiler pads the struct to a multiple of its strictest member alignment (8 bytes), making `sizeof(Person) == 16` bytes.
* **How it was corrected:** Verified against Valgrind's `HEAP SUMMARY` for `heap_example`: `total heap usage: 5 allocs, 4 frees, 1,066 bytes allocated`. Subtracting `1,024` bytes (`stdout` buffer) + `6` bytes (`"Alice\0"`) + `4` bytes (`"Bob\0"`) leaves `32` bytes across the two `Person` structs = **`16` bytes per `Person`**.

### Misconception 3: Stating `free(a)` Only Frees `a` While `b` Remains Valid, or That UAF Always Crashes
* **What the AI initially claimed:** *"Because `b = a` creates another pointer, `b[2]` is either valid or immediately causes a segmentation fault after `free(a)`."*
* **Why it was wrong:**
  1. `free(a)` deallocates the **underlying heap object** at `0x4a8c480`, not the pointer variable `a`. Therefore `b` immediately becomes a dangling pointer at the exact instant `free(a)` executes.
  2. Reading/writing `b[2]` and `b[3]` does **not** guarantee an immediate `SIGSEGV`; `glibc`'s allocator keeps freed chunks mapped in the process heap arena, so the program silently reads stale `22` and writes `1234` into freed memory—masking a critical heap-corruption vulnerability that only Valgrind catches deterministically.

---

## 6. Verbatim Valgrind Reports (Ubuntu 20.04 / Valgrind-3.18.1)

### 6.1 `./stack_example`
```text
==1079== Memcheck, a memory error detector
==1079== Copyright (C) 2002-2017, and GNU GPL'd, by Julian Seward et al.
==1079== Using Valgrind-3.18.1 and LibVEX; rerun with -h for copyright info
==1079== Command: ./stack_example
==1079== 
stack_example: recursion and stack frames
[enter] depth=0
  &local_int=0x1ffeffffd4  p_local=0x1ffeffffd4  local_int=100
  local_buf=0x1ffeffffe0  local_buf[0]=A
  &marker=0x1fff000024  marker=0
[enter] depth=1
  &local_int=0x1ffeffffa4  p_local=0x1ffeffffa4  local_int=101
  local_buf=0x1ffeffffb0  local_buf[0]=B
  &marker=0x1ffefffff4  marker=10
[enter] depth=2
  &local_int=0x1ffeffff74  p_local=0x1ffeffff74  local_int=102
  local_buf=0x1ffeffff80  local_buf[0]=C
  &marker=0x1ffeffffc4  marker=20
[enter] depth=3
  &local_int=0x1ffeffff44  p_local=0x1ffeffff44  local_int=103
  local_buf=0x1ffeffff50  local_buf[0]=D
  &marker=0x1ffeffff94  marker=30
[exit] depth=3
  &local_int=0x1ffeffff44  p_local=0x1ffeffff44  local_int=103
  local_buf=0x1ffeffff50  local_buf[0]=D
  &marker=0x1ffeffff94  marker=30
[exit] depth=2
  &local_int=0x1ffeffff74  p_local=0x1ffeffff74  local_int=102
  local_buf=0x1ffeffff80  local_buf[0]=C
  &marker=0x1ffeffffc4  marker=20
[exit] depth=1
  &local_int=0x1ffeffffa4  p_local=0x1ffeffffa4  local_int=101
  local_buf=0x1ffeffffb0  local_buf[0]=B
  &marker=0x1ffefffff4  marker=10
[exit] depth=0
  &local_int=0x1ffeffffd4  p_local=0x1ffeffffd4  local_int=100
  local_buf=0x1ffeffffe0  local_buf[0]=A
  &marker=0x1fff000024  marker=0
==1079== 
==1079== HEAP SUMMARY:
==1079==     in use at exit: 0 bytes in 0 blocks
==1079==   total heap usage: 1 allocs, 1 frees, 1,024 bytes allocated
==1079== 
==1079== All heap blocks were freed -- no leaks are possible
==1079== 
==1079== For lists of detected and suppressed errors, rerun with: -s
==1079== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
```

### 6.2 `./heap_example`
```text
==1095== Memcheck, a memory error detector
==1095== Copyright (C) 2002-2017, and GNU GPL'd, by Julian Seward et al.
==1095== Using Valgrind-3.18.1 and LibVEX; rerun with -h for copyright info
==1095== Command: ./heap_example
==1095== 
heap_example: allocations and a deliberate leak
  alice=0x4a8c480 name=0x4a8c4d0 age=30
  bob=0x4a8c520 name=0x4a8c570 age=41
==1095== 
==1095== HEAP SUMMARY:
==1095==     in use at exit: 6 bytes in 1 blocks
==1095==   total heap usage: 5 allocs, 4 frees, 1,066 bytes allocated
==1095== 
==1095== 6 bytes in 1 blocks are definitely lost in loss record 1 of 1
==1095==    at 0x4848899: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==1095==    by 0x109211: person_new (heap_example.c:21)
==1095==    by 0x1092FA: main (heap_example.c:51)
==1095== 
==1095== LEAK SUMMARY:
==1095==    definitely lost: 6 bytes in 1 blocks
==1095==    indirectly lost: 0 bytes in 0 blocks
==1095==      possibly lost: 0 bytes in 0 blocks
==1095==    still reachable: 0 bytes in 0 blocks
==1095==         suppressed: 0 bytes in 0 blocks
==1095== 
==1095== For lists of detected and suppressed errors, rerun with: -s
==1095== ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)
```

### 6.3 `./aliasing_example`
```text
==1106== Memcheck, a memory error detector
==1106== Copyright (C) 2002-2017, and GNU GPL'd, by Julian Seward et al.
==1106== Using Valgrind-3.18.1 and LibVEX; rerun with -h for copyright info
==1106== Command: ./aliasing_example
==1106== 
aliasing_example: aliasing and use-after-free (Valgrind should report it)
  a=0x4a8c480 b=0x4a8c480 a[2]=22 b[2]=22
  after free(a): b=0x4a8c480 (dangling)
==1106== Invalid read of size 4
==1106==    at 0x1092F5: main (aliasing_example.c:42)
==1106==  Address 0x4a8c488 is 8 bytes inside a block of size 20 free'd
==1106==    at 0x484B27F: free (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==1106==    by 0x1092D1: main (aliasing_example.c:38)
==1106==  Block was alloc'd at
==1106==    at 0x4848899: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==1106==    by 0x1091E4: make_numbers (aliasing_example.c:12)
==1106==    by 0x109272: main (aliasing_example.c:30)
==1106== 
  reading b[2]=22
==1106== Invalid write of size 4
==1106==    at 0x109315: main (aliasing_example.c:44)
==1106==  Address 0x4a8c48c is 12 bytes inside a block of size 20 free'd
==1106==    at 0x484B27F: free (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==1106==    by 0x1092D1: main (aliasing_example.c:38)
==1106==  Block was alloc'd at
==1106==    at 0x4848899: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==1106==    by 0x1091E4: make_numbers (aliasing_example.c:12)
==1106==    by 0x109272: main (aliasing_example.c:30)
==1106== 
==1106== Invalid read of size 4
==1106==    at 0x109323: main (aliasing_example.c:45)
==1106==  Address 0x4a8c48c is 12 bytes inside a block of size 20 free'd
==1106==    at 0x484B27F: free (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==1106==    by 0x1092D1: main (aliasing_example.c:38)
==1106==  Block was alloc'd at
==1106==    at 0x4848899: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==1106==    by 0x1091E4: make_numbers (aliasing_example.c:12)
==1106==    by 0x109272: main (aliasing_example.c:30)
==1106== 
  wrote b[3]=1234
==1106== 
==1106== HEAP SUMMARY:
==1106==     in use at exit: 0 bytes in 0 blocks
==1106==   total heap usage: 2 allocs, 2 frees, 1,044 bytes allocated
==1106== 
==1106== All heap blocks were freed -- no leaks are possible
==1106== 
==1106== For lists of detected and suppressed errors, rerun with: -s
==1106== ERROR SUMMARY: 3 errors from 3 contexts (suppressed: 0 from 0)
```

### 6.4 `./crash_example`
```text
==1111== Memcheck, a memory error detector
==1111== Copyright (C) 2002-2017, and GNU GPL'd, by Julian Seward et al.
==1111== Using Valgrind-3.18.1 and LibVEX; rerun with -h for copyright info
==1111== Command: ./crash_example
==1111== 
crash_example: deterministic NULL dereference (segmentation fault)
  requesting n=0
==1111== Invalid write of size 4
==1111==    at 0x10928A: main (crash_example.c:32)
==1111==  Address 0x0 is not stack'd, malloc'd or (recently) free'd
==1111== 
==1111== 
==1111== Process terminating with default action of signal 11 (SIGSEGV): dumping core
==1111==  Access not within mapped region at address 0x0
==1111==    at 0x10928A: main (crash_example.c:32)
==1111==  If you believe this happened as a result of a stack
==1111==  overflow in your program's main thread (unlikely but
==1111==  possible), you can try to increase the size of the
==1111==  main thread stack using the --main-stacksize= flag.
==1111==  The main thread stack size used in this run was 8388608.
==1111== 
==1111== HEAP SUMMARY:
==1111==     in use at exit: 1,024 bytes in 1 blocks
==1111==   total heap usage: 1 allocs, 0 frees, 1,024 bytes allocated
==1111== 
==1111== 1,024 bytes in 1 blocks are still reachable in loss record 1 of 1
==1111==    at 0x4848899: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==1111==    by 0x48DEAF3: _IO_file_doallocate (filedoalloc.c:101)
==1111==    by 0x48EDBFF: _IO_doallocbuf (genops.c:347)
==1111==    by 0x48ECE7F: _IO_file_overflow@@GLIBC_2.2.5 (fileops.c:746)
==1111==    by 0x48EB624: _IO_new_file_xsputn (fileops.c:1245)
==1111==    by 0x48EB624: _IO_file_xsputn@@GLIBC_2.2.5 (fileops.c:1198)
==1111==    by 0x48E0E6B: puts (ioputs.c:40)
==1111==    by 0x10925E: main (crash_example.c:27)
==1111== 
==1111== LEAK SUMMARY:
==1111==    definitely lost: 0 bytes in 0 blocks
==1111==    indirectly lost: 0 bytes in 0 blocks
==1111==      possibly lost: 0 bytes in 0 blocks
==1111==    still reachable: 1,024 bytes in 1 blocks
==1111==         suppressed: 0 bytes in 0 blocks
==1111== 
==1111== For lists of detected and suppressed errors, rerun with: -s
==1111== ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)
Segmentation fault
```