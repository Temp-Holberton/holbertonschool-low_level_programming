#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hash_tables.h"

/**
 * sdup_str - duplicates a string on the heap
 * @src: source null-terminated string
 *
 * Return: pointer to copy, or NULL on failure
 */
static char *sdup_str(const char *src)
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
 * insert_sorted - inserts a new node into the ASCII-sorted doubly linked list
 * @ht: sorted hash table
 * @node: newly allocated node to insert
 */
static void insert_sorted(shash_table_t *ht, shash_node_t *node)
{
	shash_node_t *curr;

	node->sprev = NULL;
	node->snext = NULL;

	if (ht->shead == NULL)
	{
		ht->shead = node;
		ht->stail = node;
		return;
	}

	if (strcmp(node->key, ht->shead->key) < 0)
	{
		node->snext = ht->shead;
		ht->shead->sprev = node;
		ht->shead = node;
		return;
	}

	curr = ht->shead;
	while (curr->snext != NULL && strcmp(curr->snext->key, node->key) < 0)
		curr = curr->snext;

	node->snext = curr->snext;
	node->sprev = curr;
	if (curr->snext != NULL)
		curr->snext->sprev = node;
	else
		ht->stail = node;
	curr->snext = node;
}

/**
 * make_snode - allocates and populates a sorted hash node
 * @key: non-empty key string
 * @val_dup: already-duplicated value string
 * @next: bucket chain next pointer
 *
 * Return: pointer to new node, or NULL on failure
 */
static shash_node_t *make_snode(const char *key, char *val_dup,
		shash_node_t *next)
{
	shash_node_t *node;
	char *key_dup;

	key_dup = sdup_str(key);
	if (key_dup == NULL)
		return (NULL);

	node = malloc(sizeof(shash_node_t));
	if (node == NULL)
	{
		free(key_dup);
		return (NULL);
	}

	node->key = key_dup;
	node->value = val_dup;
	node->next = next;
	node->sprev = NULL;
	node->snext = NULL;
	return (node);
}

/**
 * shash_table_create - creates a sorted hash table
 * @size: size of the array
 *
 * Return: pointer to new sorted hash table, or NULL on failure
 */
shash_table_t *shash_table_create(unsigned long int size)
{
	shash_table_t *ht;

	if (size == 0)
		return (NULL);

	ht = malloc(sizeof(shash_table_t));
	if (ht == NULL)
		return (NULL);

	ht->array = calloc(size, sizeof(shash_node_t *));
	if (ht->array == NULL)
	{
		free(ht);
		return (NULL);
	}

	ht->size = size;
	ht->shead = NULL;
	ht->stail = NULL;
	return (ht);
}

/**
 * shash_table_set - inserts or updates an element in a sorted hash table
 * @ht: sorted hash table
 * @key: non-empty key string
 * @value: value string to duplicate and associate with key
 *
 * Return: 1 on success, 0 on failure
 */
int shash_table_set(shash_table_t *ht, const char *key, const char *value)
{
	unsigned long int idx;
	shash_node_t *curr, *node;
	char *val_dup;

	if (ht == NULL || ht->array == NULL || ht->size == 0 ||
	    key == NULL || *key == '\0' || value == NULL)
		return (0);

	val_dup = sdup_str(value);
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

	node = make_snode(key, val_dup, ht->array[idx]);
	if (node == NULL)
	{
		free(val_dup);
		return (0);
	}

	ht->array[idx] = node;
	insert_sorted(ht, node);
	return (1);
}

/**
 * shash_table_get - retrieves a value by key from a sorted hash table
 * @ht: sorted hash table
 * @key: key string to search for
 *
 * Return: associated value, or NULL if not found
 */
char *shash_table_get(const shash_table_t *ht, const char *key)
{
	unsigned long int idx;
	shash_node_t *curr;

	if (ht == NULL || ht->array == NULL || ht->size == 0 ||
	    key == NULL || *key == '\0')
		return (NULL);

	idx = key_index((const unsigned char *)key, ht->size);
	curr = ht->array[idx];
	while (curr != NULL)
	{
		if (strcmp(curr->key, key) == 0)
			return (curr->value);
		curr = curr->next;
	}

	return (NULL);
}

/**
 * shash_table_print - prints a sorted hash table in ascending key order
 * @ht: sorted hash table
 */
void shash_table_print(const shash_table_t *ht)
{
	shash_node_t *curr;
	int first = 1;

	if (ht == NULL || ht->array == NULL)
		return;

	printf("{");
	curr = ht->shead;
	while (curr != NULL)
	{
		if (!first)
			printf(", ");
		printf("'%s': '%s'", curr->key, curr->value);
		first = 0;
		curr = curr->snext;
	}
	printf("}\n");
}

/**
 * shash_table_print_rev - prints a sorted hash table in descending key order
 * @ht: sorted hash table
 */
void shash_table_print_rev(const shash_table_t *ht)
{
	shash_node_t *curr;
	int first = 1;

	if (ht == NULL || ht->array == NULL)
		return;

	printf("{");
	curr = ht->stail;
	while (curr != NULL)
	{
		if (!first)
			printf(", ");
		printf("'%s': '%s'", curr->key, curr->value);
		first = 0;
		curr = curr->sprev;
	}
	printf("}\n");
}

/**
 * shash_table_delete - deletes a sorted hash table and frees all memory
 * @ht: sorted hash table
 */
void shash_table_delete(shash_table_t *ht)
{
	shash_node_t *curr, *next;

	if (ht == NULL)
		return;

	curr = ht->shead;
	while (curr != NULL)
	{
		next = curr->snext;
		free(curr->key);
		free(curr->value);
		free(curr);
		curr = next;
	}

	free(ht->array);
	free(ht);
}
