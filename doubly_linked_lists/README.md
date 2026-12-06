# Doubly Linked Lists

Low-level C implementations and operations for doubly linked lists (`dlistint_t`) using Betty style and `gcc -Wall -Werror -Wextra -pedantic -std=gnu89`.

## Files

| File | Description |
| --- | --- |
| `lists.h` | Header file with the `dlistint_t` structure definition and function prototypes (`print_dlistint`, `dlistint_len`, `add_dnodeint`, `add_dnodeint_end`, `free_dlistint`, `get_dnodeint_at_index`, `sum_dlistint`, `insert_dnodeint_at_index`, `delete_dnodeint_at_index`). |
| `0-print_dlistint.c` | Function `print_dlistint` that prints all integer elements of a `dlistint_t` list and returns the node count. |
| `1-dlistint_len.c` | Function `dlistint_len` that returns the number of elements in a `dlistint_t` list. |
| `2-add_dnodeint.c` | Function `add_dnodeint` that inserts a new `dlistint_t` node at the beginning of the list. |
| `3-add_dnodeint_end.c` | Function `add_dnodeint_end` that appends a new `dlistint_t` node at the end of the list. |
| `4-free_dlistint.c` | Function `free_dlistint` that frees all nodes of a `dlistint_t` list. |
| `5-get_dnodeint.c` | Function `get_dnodeint_at_index` that returns the node at a given zero-based index or `NULL` if out of range. |
| `6-sum_dlistint.c` | Function `sum_dlistint` that returns the sum of `n` across all nodes in a `dlistint_t` list, or `0` if empty. |
| `7-insert_dnodeint.c` | Function `insert_dnodeint_at_index` that inserts a new `dlistint_t` node at a given index. |
| `8-delete_dnodeint.c` | Function `delete_dnodeint_at_index` that deletes the node at a given index and returns `1` on success or `-1` on failure. |
