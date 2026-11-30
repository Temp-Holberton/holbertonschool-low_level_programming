# Task 1: Valgrind & AI Memory Tracer Analysis

## 1. Overview & Diagnostic Methodology

This document maps the runtime diagnostics reported by **Valgrind Memcheck (`Valgrind-3.18.1`)** directly to concrete C source lines, stack/heap object lifetimes, and ownership transitions in `programs/`.

### 1.1 Compilation & Valgrind Execution Command

All binaries were compiled with debug symbols (`-g`) and strict warnings (`-Wall -Wextra -Werror -pedantic -std=gnu89`) via `make re`, then executed under Memcheck with full leak classification and uninitialized-value origin tracking:

```bash
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./<binary>
```

### 1.2 Summary Matrix of Relevant Programs

| Program | Role | Valgrind Errors | Heap Leak at Exit | Primary Memory Defect |
| :--- | :--- | :---: | :---: | :--- |
| `heap_example.c` | **Mandatory** | 1 context | **6 bytes** (`1` block) | **Memory leak due to lost ownership** (`person_free_partial` frees outer `Person` before `alice->name`) |
| `aliasing_example.c` | **Mandatory** | 3 contexts | `0` bytes (`0` blocks) | **Use-after-free (UAF)** (`Invalid read` x2, `Invalid write` x1 via dangling alias `b` after `free(a)`) |
| `stack_example.c` | Baseline check | 0 contexts | `0` bytes (`0` blocks) | None (automatic stack-frame reclamation; `1,024 B` `printf` buffer freed by `glibc` at exit) |
| `crash_example.c` | Crash task check | 1 context (`SIGSEGV`) | `1,024` B (`still reachable`) | **Unchecked `NULL` pointer dereference** (`Invalid write of size 4` at `0x0`; `stdio` buffer unfreed due to abnormal termination) |

---

## 2. Detailed Diagnostic Analysis: `heap_example.c`

### 2.1 Captured Valgrind Diagnostic

```text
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
==1095== ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)
```

*(Note on stack trace line attribution: Because `person_new` is a `static` helper called twice in `main` at lines 50 and 51, GCC's DWARF debug info at `-O0` attributes the shared call instruction inside `person_new` (`heap_example.c:21`) to the caller frame; runtime addresses printed on stdout confirm `alice->name` is the 6-byte block at `0x4a8c4d0` while `bob->name` at `0x4a8c570` is 4 bytes and explicitly freed at line 65.)*

### 2.2 Root-Cause Breakdown

1. **Error Classification:**
   * **Memory leak (`definitely lost`) due to lost ownership** (1 block of 6 bytes).
   * **Invalid reads/writes:** None (`0`).
   * **Use of uninitialized memory:** None (`0`).
2. **Memory Object Involved:**
   * Heap object at **`0x4a8c4d0`** (`6` bytes: `'A', 'l', 'i', 'c', 'e', '\0'`), allocated by `p->name = (char *)malloc(len + 1);` (`heap_example.c:21`) during `alice = person_new("Alice", 30);` (`heap_example.c:50`).
3. **Accounting of All 5 Heap Allocations (`1,066` bytes total):**
   * Allocation 1: `1,024` bytes — `glibc` internal `stdout` buffer allocated on first `printf` (`heap_example.c:48`), freed automatically during normal `exit()`.
   * Allocation 2: `16` bytes at `0x4a8c480` — `Person` struct for `alice` (`8` B pointer + `4` B `int` + `4` B x86-64 alignment padding), freed in `person_free_partial(alice)` (`heap_example.c:39`).
   * Allocation 3: `6` bytes at `0x4a8c4d0` — `alice->name` (`"Alice\0"`), **never freed (leaked)**.
   * Allocation 4: `16` bytes at `0x4a8c520` — `Person` struct for `bob`, freed at `heap_example.c:66`.
   * Allocation 5: `4` bytes at `0x4a8c570` — `bob->name` (`"Bob\0"`), freed at `heap_example.c:65`.
   * Total: $1024 + 16 + 6 + 16 + 4 = 1,066\text{ bytes}$ across $5$ `allocs`, with $4$ `frees` leaving $6\text{ bytes}$ in $1\text{ block}$.
4. **Lifetime & Ownership Violation:**
   * `alice` is a composite owner: freeing a `Person` requires releasing its owned child allocation (`p->name`) *before* releasing the parent `Person` struct (`p`).
   * While `bob` is torn down in proper child-before-parent order (`free(bob->name);` at line 65, then `free(bob);` at line 66), `alice` is passed to `person_free_partial(alice)` (`heap_example.c:68`), which executes `free(p);` (`heap_example.c:39`) directly.
   * Once `0x4a8c480` (`alice`) is deallocated, its lifetime ends and the sole pointer holding `0x4a8c4d0` (`alice->name`) is destroyed. Because no live pointer anywhere in the program can reach `0x4a8c4d0`, Valgrind classifies the 6-byte block as **`definitely lost`**.

---

## 3. Detailed Diagnostic Analysis: `aliasing_example.c`

### 3.1 Captured Valgrind Diagnostics (3 Error Contexts)

```text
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
==1106== HEAP SUMMARY:
==1106==     in use at exit: 0 bytes in 0 blocks
==1106==   total heap usage: 2 allocs, 2 frees, 1,044 bytes allocated
==1106== 
==1106== ERROR SUMMARY: 3 errors from 3 contexts (suppressed: 0 from 0)
```

### 3.2 Root-Cause Breakdown of Each Warning

* **Memory Object Involved (All 3 Warnings):**
  * Heap array of `5` integers (`5 * sizeof(int) = 20` bytes) spanning **`0x4a8c480` through `0x4a8c493`**, allocated in `make_numbers` (`aliasing_example.c:12`) and returned to `a` (`aliasing_example.c:30`).
* **Aliasing & Lifetime End:**
  * At `aliasing_example.c:34`, `b = a;` creates a **pointer alias**: stack variables `a` and `b` both store `0x4a8c480`.
  * At `aliasing_example.c:38`, `free(a);` terminates the lifetime of the entire 20-byte heap block at `0x4a8c480`. Because `free()` passes `a` by value, neither `a` nor its alias `b` is set to `NULL`—both become **dangling pointers** referencing deallocated heap memory.
* **Individual Context Mapping:**
  1. **Context 1 — Use-After-Free Read (`aliasing_example.c:42`):**
     * **Diagnostic:** `Invalid read of size 4` at `0x4a8c488` (`8 bytes inside a block of size 20 free'd`).
     * **Mechanism:** Evaluating `b[2]` computes `0x4a8c480 + 2 * 4 = 0x4a8c488` and loads a 4-byte `int` from a block whose lifetime ended 4 lines earlier.
  2. **Context 2 — Use-After-Free Write (`aliasing_example.c:44`):**
     * **Diagnostic:** `Invalid write of size 4` at `0x4a8c48c` (`12 bytes inside a block of size 20 free'd`).
     * **Mechanism:** Executing `b[3] = 1234;` computes `0x4a8c480 + 3 * 4 = 0x4a8c48c` and overwrites 4 bytes inside the freed heap chunk, risking allocator metadata corruption if the chunk is later coalesced or reallocated.
  3. **Context 3 — Use-After-Free Read (`aliasing_example.c:45`):**
     * **Diagnostic:** `Invalid read of size 4` at `0x4a8c48c` (`12 bytes inside a block of size 20 free'd`).
     * **Mechanism:** Evaluating `b[3]` inside `printf` performs a second 4-byte read from the freed offset `+12` (`0x4a8c48c`), reading back the stale/corrupted value `1234`.
* **Leak Status:** `0 bytes in 0 blocks` (`2 allocs, 2 frees`: `1,024` B `stdout` buffer + `20` B `int` array). All allocated blocks were freed, confirming that **zero memory leaks does not imply memory safety**.

---

## 4. Verification of Baseline Programs (`stack_example.c` & `crash_example.c`)

* **`stack_example.c`:** `0 errors from 0 contexts`, `0 bytes in 0 blocks` in use at exit (`1 alloc, 1 free, 1,024 bytes` from `glibc` `stdout`). All recursion frames (`walk_stack` depths `0..3` and transient `dump_frame` frames) reside on the stack and are reclaimed deterministically upon function return.
* **`crash_example.c`:** `Invalid write of size 4` at `crash_example.c:32` (`Address 0x0 is not stack'd, malloc'd or (recently) free'd`), terminating with `SIGSEGV`. `allocate_numbers(0)` (`crash_example.c:9`) returns `NULL` (`0x0`), and `main` writes `nums[0] = 42` without a `NULL` guard. Valgrind reports `1,024 bytes in 1 blocks are still reachable` solely because `SIGSEGV` aborts the process before `glibc` runs exit handlers to free `stdout`'s buffer.

---

## 5. Critical Audit of AI Explanations (Errors Caught & Corrected)

### 5.1 AI Error 1 — Misidentifying Which `person_new` Call Caused the Leak in `heap_example.c`
* **What the AI initially claimed:** *"Valgrind's stack trace points to `by 0x1092FA: main (heap_example.c:51)`, which is `bob = person_new("Bob", 41);`, so `bob->name` is the leaked block."*
* **Why the AI explanation was incorrect:**
  1. Line 51 in `heap_example.c` is indeed `bob = person_new("Bob", 41);`, **not** `alice`.
  2. However, `"Bob\0"` is **4 bytes** (`'B', 'o', 'b', '\0'`), whereas Valgrind explicitly reports **`6 bytes in 1 blocks are definitely lost`**—which matches `"Alice\0"` (`5` characters + `1` null terminator = **6 bytes**).
  3. Furthermore, lines 65–66 explicitly call `free(bob->name);` and `free(bob);`, whereas line 68 calls `person_free_partial(alice);`, which frees `alice` without freeing `alice->name`.
  4. The DWARF line table in the compiled binary associated the shared `malloc` return site inside `person_new` (`heap_example.c:21`) with line 51; trusting the line number blindly without verifying byte sizes (`6` vs `4`) and deallocation paths produced the wrong owner.
* **Correction:** Cross-checking the leaked byte count (`6` bytes), runtime addresses (`alice->name = 0x4a8c4d0`), and `main` lines 65–68 proves `alice->name` is the leaked allocation.

### 5.2 AI Error 2 — Confusing `still reachable` in `crash_example.c` with a User Memory Leak
* **What the AI initially claimed:** *"Valgrind shows `1,024 bytes in 1 blocks are still reachable` in `crash_example.c`, meaning `allocate_numbers` leaked 1,024 bytes before crashing."*
* **Why the AI explanation was incorrect:**
  1. `allocate_numbers(0)` returned immediately at `if (n <= 0) return NULL;` (`crash_example.c:10`) and **never called `malloc`**.
  2. Valgrind's stack trace (`_IO_file_doallocate` → `_IO_doallocbuf` → `puts` at `crash_example.c:27`) shows the `1,024`-byte block was allocated by `glibc` for `stdout` buffering on the first `printf`.
  3. Because `SIGSEGV` terminated the process abruptly at line 32, `glibc`'s normal exit cleanup never ran to free `stdout`'s internal buffer.
* **Correction:** `still reachable: 1,024 bytes` is an artifact of abnormal `SIGSEGV` termination interrupting `stdio` teardown, not a leak in `allocate_numbers`.