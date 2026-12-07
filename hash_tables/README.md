# Hash Tables

Implementation of a hash table data structure using chaining collision resolution in C, following Betty style and compiling with `gcc -Wall -Werror -Wextra -pedantic -std=gnu89`.

## Files

| File | Description |
| --- | --- |
| `hash_tables.h` | Header file containing data structure definitions (`hash_node_t`, `hash_table_t`) and function prototypes (`hash_table_create`, `hash_djb2`, `key_index`, `hash_table_set`, `hash_table_get`, `hash_table_print`, `hash_table_delete`). |
| `0-hash_table_create.c` | Function `hash_table_create` that allocates and initializes a new hash table of a given size. |
| `1-djb2.c` | Function `hash_djb2` implementing the `djb2` string hash algorithm. |
| `2-key_index.c` | Function `key_index` that maps a `djb2` hash value to a valid array index modulo `size`. |
| `3-hash_table_set.c` | Function `hash_table_set` that inserts or updates key/value pairs using head insertion on collision. |
| `4-hash_table_get.c` | Function `hash_table_get` that retrieves the value associated with a given key or returns `NULL`. |
| `5-hash_table_print.c` | Function `hash_table_print` that prints key/value pairs in Python-dictionary format across array buckets and chains. |
| `6-hash_table_delete.c` | Function `hash_table_delete` that frees all nodes, keys, values, array slots, and the hash table struct. |
