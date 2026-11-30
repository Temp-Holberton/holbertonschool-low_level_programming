# Task 2: Deterministic Crash Report (`programs/crash_example.c`)

## 1. Crash Description & Runtime Evidence

When executing `./crash_example` (compiled with `-Wall -Wextra -Werror -pedantic -std=gnu89 -g`), the program deterministically terminates with `SIGSEGV` (signal `11`, segmentation fault) immediately after printing its initial status lines:

```text
crash_example: deterministic NULL dereference (segmentation fault)
  requesting n=0
Segmentation fault
```

Valgrind Memcheck (`Valgrind-3.18.1`) isolates the exact faulting instruction and target virtual address:

```text
==1111== Invalid write of size 4
==1111==    at 0x10928A: main (crash_example.c:32)
==1111==  Address 0x0 is not stack'd, malloc'd or (recently) free'd
==1111== 
==1111== Process terminating with default action of signal 11 (SIGSEGV): dumping core
==1111==  Access not within mapped region at address 0x0
==1111==    at 0x10928A: main (crash_example.c:32)
```

* **Faulting Location:** `main()` in `programs/crash_example.c`, line `32` (`nums[0] = 42;`).
* **Faulting Operation:** A 4-byte (`sizeof(int)`) store instruction attempting to write the integer `42` to virtual address `0x0`.
* **Category of Undefined Behavior:** **Dereferencing a null pointer** (`NULL` pointer dereference / invalid memory write to an unmapped virtual address, violating ISO C99/C89 §6.5.3.2 & SEI CERT C rule **EXP34-C**: *Do not dereference null pointers*).

---

## 2. Full Causal Chain (Code $\rightarrow$ Memory State $\rightarrow$ Hardware Fault)

The crash is 100% deterministic across every run because of four sequential steps:

1. **Zero-Length Request Initialized on the Stack (`crash_example.c:24–25`):**
   * `main` allocates two local variables inside its stack frame: `int *nums = NULL;` (8 bytes) and `int n = 0;` (4 bytes).
2. **Intentional `NULL` Return from `allocate_numbers` (`crash_example.c:9–10` & `30`):**
   * `main` calls `nums = allocate_numbers(n);` passing `n = 0`.
   * Inside `allocate_numbers(int n)`, the guard `if (n <= 0) return NULL;` evaluates to true (`0 <= 0`) and returns `NULL` (`(void *)0`, virtual address `0x0`) without ever invoking `malloc`.
   * `main` stores `0x0` into its stack-resident pointer variable `nums`.
3. **Missing `NULL` Check in Caller (`crash_example.c:30–32`):**
   * `main` violates the contract of `allocate_numbers` (which explicitly signals invalid/empty requests by returning `NULL`) and proceeds directly to line `32` without checking `if (!nums)`.
4. **Pointer Arithmetic & Invalid Write (`crash_example.c:32`):**
   * Evaluating `nums[0] = 42;` computes the target address `nums + 0 * sizeof(int) = 0x0 + 0 = 0x0`.
   * The CPU executes a 4-byte write to virtual address `0x0`. Because Linux leaves page zero (`0x0000000000000000`–`0x0000000000000fff`) **unmapped** in every user-space process's virtual address space specifically to trap null-pointer dereferences, the Memory Management Unit (MMU) raises a page fault, and the Linux kernel delivers `SIGSEGV` (`signal 11`), terminating the process immediately.

---

## 3. Memory Region Classification (Stack vs. Heap)

* **Where the pointer variable lives (Stack):** The pointer `nums` itself is a local variable stored in `main`'s **stack frame** (holding the value `0x0`).
* **Whether heap memory was allocated (None):** No user **heap** allocation ever occurred because `allocate_numbers(0)` returned `NULL` before reaching `malloc` (`crash_example.c:12`). *(Note: The 1,024-byte heap block reported as `still reachable` by Valgrind belongs exclusively to `glibc`'s internal `stdout` buffer created during `printf` at line 27, which was not torn down because `SIGSEGV` aborted exit handlers.)*
* **Target of the invalid access (Neither stack nor heap):** The faulting write targets virtual address `0x0`—the **unmapped zero page**—which belongs to neither the stack segment nor the heap segment.

---

## 4. Critical Evaluation of AI-Proposed Causes & Fixes

When prompted to diagnose `crash_example.c` and propose fixes, an AI assistant produced four hypotheses/suggestions. Below is a critical evaluation separating accurate reasoning from speculative or incorrect claims:

| AI Proposal / Hypothesis | Verdict | Technical Evaluation |
| :--- | :--- | :--- |
| **1. "The crash is caused by `allocate_numbers(0)` returning `NULL` due to `if (n <= 0)` and `main` dereferencing `nums[0]` without checking for `NULL`."** | **Correct** | Accurately identifies both halves of the causal chain: `allocate_numbers` returns `0x0` when `n == 0`, and `main` performs an unchecked write (`nums[0] = 42`) to address `0x0`. |
| **2. "`malloc(0)` failed or returned `NULL` because allocating 0 bytes is undefined in C."** | **Incorrect** | `malloc(0)` is **never reached** in `crash_example.c`. Execution returns at line `10` (`if (n <= 0) return NULL;`) two lines before `malloc` (`crash_example.c:12`). Blaming `malloc(0)` misreads the control flow. |
| **3. "The program might be overflowing a heap buffer or corrupting heap metadata at `nums[0]`."** | **Speculative & Incorrect** | No heap buffer exists for `nums`; `nums` is `0x0`, not a valid heap pointer. Furthermore, Valgrind proves the fault is an `Invalid write of size 4` at `Address 0x0`, not a heap out-of-bounds write. |
| **4. "Fix by changing `int n = 0;` to `int n = 5;` in `main` (without adding a `NULL` check)."** | **Incomplete / Unsafe Fix** | While `n = 5` prevents `allocate_numbers` from returning `NULL` in this single run, omitting `if (!nums)` leaves `main` vulnerable to crashing whenever `allocate_numbers` returns `NULL` (either for `n <= 0` or on genuine `malloc` exhaustion). |

---

## 5. *(Optional)* Suggested Fix

*(Per task instructions, `programs/crash_example.c` was left unmodified during analysis. Below is the minimal defensive fix for reference.)*

To make `main` safe against both invalid sizes (`n <= 0`) and `malloc` failure (`NULL` return), validate `nums` immediately after calling `allocate_numbers` before dereferencing:

```c
    nums = allocate_numbers(n);
    if (!nums)
    {
        fprintf(stderr, "Error: failed to allocate array for n=%d\n", n);
        return (1);
    }

    nums[0] = 42;
```

* If `n` is also intended to allocate a valid array (e.g., `int n = 5;`), combining `n > 0` **with** the `if (!nums)` guard ensures both normal execution and fail-safe error handling.