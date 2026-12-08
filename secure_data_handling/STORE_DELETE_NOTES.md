# Store Deletion & Lifetime Reference (`store.c` — Task 4)

## Two Deletion Modes in `store_delete(st, id, out)`
- **Transfer ownership (`out != NULL`)**: Detaches `cur` from the linked list, writes `*out = cur->sess`, frees the list node `cur`, and returns `1` without destroying `cur->sess`. Ownership passes to the caller.
- **Delete-and-destroy (`out == NULL`)**: Detaches `cur` from the linked list, calls `session_destroy(cur->sess)`, frees `cur`, and returns `1` (used by `DEL` in `main.c`).

## List Integrity & Lifetime Guarantees
- **Head vs. middle/tail unlinking**: When `prev == NULL`, `st->head` updates to `cur->next`; otherwise `prev->next` skips `cur` to `cur->next`, leaving no dangling links.
- **No use-after-free or double free**: When `out != NULL`, `cur->sess` is not freed during `store_delete`; when `out == NULL`, `cur->sess` is destroyed once and no longer reachable in the store or via `out`.
- **Clean teardown (`store_destroy`)**: Traverses `next = cur->next` before freeing `cur` and `cur->sess`, resetting `st->head = NULL`.
