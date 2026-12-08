# Final Regression Suite Reference (`session.c` & `store.c` — Task 6)

## Invariants Verified Across the Full Suite
- **Build discipline (`make re`)**: Runs a clean rebuild (`make clean && make all`) compiling with `-std=gnu89 -Wall -Wextra -Werror -pedantic -g` so warnings are treated as errors and stale object files never linger.
- **Session ownership & lifetime (`session.c`)**: `session_create` duplicates `id` and owns `data`, cleans up partial allocations on failure, and `session_destroy` frees `id`, `data`, and the session struct safely.
- **Safe data updates (`session.c`)**: `session_set_data` stages `realloc` through a temporary pointer so failed resizes preserve `s->data` and `s->data_len`, and clears cleanly (`data = NULL`, `data_len = 0`) when length is `0`.
- **Store insertion & failure paths (`store.c`)**: `store_add` destroys non-`NULL` orphan sessions on invalid arguments, duplicate `id`s, or node allocation failure without leaking memory or corrupting existing entries.
- **Deletion & repeated lifecycles (`store.c`)**: `store_delete` unlinks head or interior nodes cleanly and respects both `out != NULL` (transfer ownership without destroying) and `out == NULL` (destroy session); `store_destroy` is idempotent across `CLEAR`, missing-ID deletes, empty stores, and `EXIT`.
