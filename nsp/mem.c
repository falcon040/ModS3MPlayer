/* Original libnspmod allocator, with cleanup for repeated songs. */
#include <stdio.h>
#include <stdlib.h>
#include "mem.h"

typedef struct MemNode {
    void *data;
    struct MemNode *next;
} MemNode;
static MemNode *permanent;
static MemNode *song;

static void *allocIn(MemNode **head, unsigned size)
{
    MemNode *node = (MemNode *)malloc(sizeof(*node));
    if (!node) { fprintf(stderr, "Out of memory\n"); exit(1); }
    node->data = calloc(size ? size : 1, 1);
    if (!node->data) { free(node); fprintf(stderr, "Out of memory\n"); exit(1); }
    node->next = *head;
    *head = node;
    return node->data;
}
void *memPerm(unsigned size) { return allocIn(&permanent, size); }
void *memSong(unsigned size) { return allocIn(&song, size); }
static void release(MemNode **head)
{
    while (*head) {
        MemNode *next = (*head)->next;
        free((*head)->data);
        free(*head);
        *head = next;
    }
}
void memPermFree(void) { release(&permanent); }
void memSongFree(void) { release(&song); }
