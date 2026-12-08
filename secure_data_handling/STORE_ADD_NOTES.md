# Store Insertion Reference (`store.c` — Task 3)

## Ownership Rule for `store_add(st, s)`
- Once `store_add` receives a non-`NULL` session pointer `s`, `store_add` takes responsibility for `s` on both success and failure paths (matching `cmd_add` in `main.c`, which does not retain or free `s` when `store_add` returns `0`).
- If `s` is `NULL`, `store_add` returns `0` immediately.

## Failure Cases Handled Without Leaks or Dangling State
- **Invalid store or missing session ID (`!st || !s->id`)**: Calls `session_destroy(s)` and returns `0` without modifying `st`.
- **Duplicate ID (`strcmp(cur->sess->id, s->id) == 0`)**: Calls `session_destroy(s)` and returns `0` without inserting a duplicate node or orphaning `s`.
- **Node allocation failure (`!node_create(s)`)**: Calls `session_destroy(s)` and returns `0` so the newly created session is not leaked when `malloc` for `node_t` fails.
- **Success path**: Prepends the new `node_t` to `st->head` and returns `1`, transferring lifecycle management of the node and session to `store_delete` / `store_destroy`.
