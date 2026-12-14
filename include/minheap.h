#ifndef MINHEAP_H
#define MINHEAP_H

#include "huff_error.h"
#include "huff_tree.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct MinHeap {
    HuffNode **data;
    size_t size;
    size_t capacity;
} MinHeap;

MinHeap *minheap_create(size_t capacity);
void minheap_destroy(MinHeap *heap, bool free_nodes);
HuffStatus minheap_push(MinHeap *heap, HuffNode *node);
HuffNode *minheap_pop(MinHeap *heap);
size_t minheap_size(const MinHeap *heap);

#endif /* MINHEAP_H */
