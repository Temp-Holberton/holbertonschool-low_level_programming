# Full Cleanup & Lifecycle Hardening Reference (`store.c` — Task 5)

## Idempotent & Empty-Store Safety
- Calling `store_destroy` on a `NULL` store pointer or an already-empty store (`st->head == NULL`) safely does nothing.
- Setting `st->head = NULL` after destroying all nodes leaves the store in a clean empty state so repeated `CLEAR` cycles (`store_destroy(&st); store_init(&st);`) and `EXIT` (`store_destroy(&st)`) never double-free nodes or sessions.

## Defensive Node Teardown
- Saves `next = cur->next` before destroying or freeing `cur`, avoiding use-after-free on `cur->next`.
- Calls `session_destroy(cur->sess)` (safe when `cur->sess` is `NULL`), clears `cur->sess = NULL` and `cur->next = NULL`, and frees `cur` before advancing.
