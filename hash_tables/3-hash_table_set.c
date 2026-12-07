#include <stdlib.h>
#include <string.h>
#include "hash_tables.h"

/**
 * dup_str - duplicates a string on the heap
 * @src: source null-terminated string
 *
 * Return: pointer to newly allocated copy, or NULL on failure
 */
static char *dup_str(const char *src)
{
	char *copy;
	size_t len;

	len = strlen(src) + 1;
	copy = malloc(len);
	if (copy == NULL)
		return (NULL);

	memcpy(copy, src, len);
	return (copy);
}

/**
 * make_node - allocates and initializes a new hash node
 * @key: non-empty key string
 * @val_dup: already-duplicated value string
 * @next: next pointer for bucket insertion
 *
 * Return: pointer to new node, or NULL on failure
 */
static hash_node_t *make_node(const char *key, char *val_dup,
		hash_node_t *next)
{
	hash_node_t *node;
	char *key_dup;

	key_dup = dup_str(key);
	if (key_dup == NULL)
		return (NULL);

	node = malloc(sizeof(hash_node_t));
	if (node == NULL)
	{
		free(key_dup);
		return (NULL);
	}

	node->key = key_dup;
	node->value = val_dup;
	node->next = next;
	return (node);
}

/**
 * hash_table_set - adds or updates an element in the hash table
 * @ht: hash table to modify
 * @key: key string (must not be NULL or empty)
 * @value: value string to duplicate and associate with key
 *
 * Return: 1 on success, 0 on failure
 */
int hash_table_set(hash_table_t *ht, const char *key, const char *value)
{
	unsigned long int idx;
	hash_node_t *curr, *new_node;
	char *val_dup;

	if (ht == NULL || ht->array == NULL || ht->size == 0 ||
	    key == NULL || *key == '\0' || value == NULL)
		return (0);

	val_dup = dup_str(value);
	if (val_dup == NULL)
		return (0);

	idx = key_index((const unsigned char *)key, ht->size);
	curr = ht->array[idx];
	while (curr != NULL)
	{
		if (strcmp(curr->key, key) == 0)
		{
			free(curr->value);
			curr->value = val_dup;
			return (1);
		}
		curr = curr->next;
	}

	new_node = make_node(key, val_dup, ht->array[idx]);
	if (new_node == NULL)
	{
		free(val_dup);
		return (0);
	}

	ht->array[idx] = new_node;
	return (1);
}
