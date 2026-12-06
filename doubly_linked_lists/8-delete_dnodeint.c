#include <stdlib.h>
#include "lists.h"

/**
 * delete_dnodeint_at_index - deletes the node at index of a dlistint_t list
 * @head: double pointer to the head of the doubly linked list
 * @index: zero-based index of the node to delete
 *
 * Return: 1 if it succeeded, -1 if it failed
 */
int delete_dnodeint_at_index(dlistint_t **head, unsigned int index)
{
	dlistint_t *target;
	unsigned int i;

	if (head == NULL || *head == NULL)
		return (-1);

	target = *head;

	if (index == 0)
	{
		*head = target->next;
		if (*head != NULL)
			(*head)->prev = NULL;
		free(target);
		return (1);
	}

	i = 0;
	while (target != NULL && i < index)
	{
		target = target->next;
		i++;
	}

	if (target == NULL)
		return (-1);

	target->prev->next = target->next;
	if (target->next != NULL)
		target->next->prev = target->prev;

	free(target);
	return (1);
}
