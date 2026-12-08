# Session Fixes Reference (`session.c`)

## Summary of Changes
- **Input validation & `id` ownership (`session_create`)**: Rejected `NULL` `id` or `NULL` `data` when `data_len > 0`. Duplicated `id` onto the heap via a helper (`dup_cstr`) instead of storing a borrowed pointer whose lifetime could expire after `main.c` reuses its input buffer.
- **Partial allocation cleanup (`session_create`)**: Freed `s->id` and `s` if `malloc(data_len)` fails after `s` and `s->id` have been allocated, preventing leaks on error paths.
- **Safe `realloc` handling (`session_set_data`)**: Stored the `realloc` result in a temporary pointer (`tmp`) first and returned `0` without overwriting `s->data` or zeroing `s->data_len` when `realloc` fails.
- **Balanced destruction (`session_destroy`)**: Freed `s->id`, `s->data`, and `s` cleanly now that `s->id` is owned by the session and initialized to `NULL` when `data_len == 0`.
- **Standard C style (`malloc` / `realloc`)**: Removed redundant pointer casts on `malloc` and `realloc` calls in `-std=gnu89` C code.
