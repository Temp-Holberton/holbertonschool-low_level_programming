# Singly Linked Lists

Low-level C implementations and operations for singly linked lists (`list_t`) using Betty style and `gcc -Wall -Werror -Wextra -pedantic -std=gnu89`.

## Files

| File | Description |
| --- | --- |
| `lists.h` | Header file with the `list_t` structure definition and function prototypes (`_putchar`, `print_list`, `list_len`, `add_node`, `add_node_end`, `free_list`). |
| `0-print_list.c` | Function `print_list` that prints all elements of a `list_t` list (`[0] (nil)` when `str` is `NULL`) and returns the node count. |
| `1-list_len.c` | Function `list_len` that returns the number of elements in a `list_t` list. |
| `2-add_node.c` | Function `add_node` that duplicates a string and prepends a new `list_t` node to the start of the list. |
| `3-add_node_end.c` | Function `add_node_end` that duplicates a string and appends a new `list_t` node to the end of the list. |
| `4-free_list.c` | Function `free_list` that frees each node's string and node allocation across a `list_t` list. |
| `100-first.c` | Constructor function that runs before `main` and prints the tortoise message. |
