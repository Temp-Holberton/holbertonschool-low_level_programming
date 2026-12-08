# Task 0 Reference: Secure Data Handling Lab

## File Responsibilities & Scope
- `main.c`: Parses stdin commands (`ADD`, `GET`, `SET`, `DEL`, `CLEAR`, `EXIT`) and prints responses. Do NOT modify.
- `Makefile`: Builds `secure_store` with `-std=gnu89 -Wall -Wextra -Werror -pedantic -g`. Do NOT modify.
- `session.h` / `store.h`: Define `session_t`, `node_t`, `store_t`, and public API prototypes. Keep unchanged unless strictly needed.
- `session.c`: Allocates/frees `session_t` and manages `id` and `data` buffers (`session_create`, `session_set_data`, `session_destroy`). Allowed to modify.
- `store.c`: Manages singly linked list of `node_t` entries (`store_init`, `store_add`, `store_get`, `store_delete`, `store_destroy`). Allowed to modify.

## Data Flow & Memory Lifecycle
1. `ADD <id> <uid> <data>`: `main.c` parses tokens from stack buffer `line`, calls `session_create(...)`, and inserts via `store_add(...)`.
2. `GET <id>`: Looks up matching `id` via `store_get(...)` and prints session metadata.
3. `SET <id> <data>`: Finds session via `store_get(...)` and updates payload via `session_set_data(...)`.
4. `DEL <id>`: Removes node and destroys session via `store_delete(st, id, NULL)`.
5. `CLEAR` / `EXIT`: Tears down all nodes and sessions via `store_destroy(&st)`.

## Key Flaws Spotted in Starter Code
- `session_create`: Assigns `s->id` without duplicating the string; leaks `s` if `malloc(data_len)` fails.
- `session_set_data`: Overwrites `s->data` with `realloc` return before checking `NULL`.
- `session_destroy`: Frees `s->id` even if not heap-owned by the session.
- `store_delete`: Calls `session_destroy(cur->sess)` even when `out` is provided, risking dangling pointers on transfer semantics.
