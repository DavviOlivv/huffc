#include "minheap.h"
#include <stdint.h>
#include <stdlib.h>

static bool node_less(const HuffNode *a, const HuffNode *b) {
    if (a->freq != b->freq) {
        return a->freq < b->freq;
    }
    return a->min_symbol < b->min_symbol;
}

static void swap_nodes(HuffNode **a, HuffNode **b) {
    HuffNode *tmp = *a;
    *a = *b;
    *b = tmp;
}

static void sift_up(MinHeap *heap, size_t idx) {
    while (idx > 0U) {
        size_t parent = (idx - 1U) / 2U;
        if (!node_less(heap->data[idx], heap->data[parent])) {
            break;
        }
        swap_nodes(&heap->data[idx], &heap->data[parent]);
        idx = parent;
    }
}

static void sift_down(MinHeap *heap, size_t idx) {
    for (;;) {
        size_t left = 2U * idx + 1U;
        size_t right = 2U * idx + 2U;
        size_t smallest = idx;

        if (left < heap->size && node_less(heap->data[left], heap->data[smallest])) {
            smallest = left;
        }
        if (right < heap->size && node_less(heap->data[right], heap->data[smallest])) {
            smallest = right;
        }
        if (smallest == idx) {
            break;
        }
        swap_nodes(&heap->data[idx], &heap->data[smallest]);
        idx = smallest;
    }
}

MinHeap *minheap_create(size_t capacity) {
    if (capacity == 0U || capacity > SIZE_MAX / sizeof(HuffNode *)) {
        return NULL;
    }

    MinHeap *heap = malloc(sizeof(*heap));
    if (heap == NULL) {
        return NULL;
    }

    heap->data = malloc(capacity * sizeof(*heap->data));
    if (heap->data == NULL) {
        free(heap);
        return NULL;
    }

    heap->size = 0U;
    heap->capacity = capacity;
    return heap;
}

void minheap_destroy(MinHeap *heap, bool free_nodes) {
    if (heap == NULL) {
        return;
    }
    if (free_nodes && heap->data != NULL) {
        for (size_t i = 0U; i < heap->size; ++i) {
            huff_tree_destroy(heap->data[i]);
        }
    }
    free(heap->data);
    free(heap);
}

HuffStatus minheap_push(MinHeap *heap, HuffNode *node) {
    if (heap == NULL || node == NULL || heap->size >= heap->capacity) {
        return HUFF_ERR_INVALID_ARG;
    }
    heap->data[heap->size] = node;
    sift_up(heap, heap->size);
    heap->size++;
    return HUFF_OK;
}

HuffNode *minheap_pop(MinHeap *heap) {
    if (heap == NULL || heap->size == 0U) {
        return NULL;
    }
    HuffNode *min_node = heap->data[0];
    heap->size--;
    if (heap->size > 0U) {
        heap->data[0] = heap->data[heap->size];
        sift_down(heap, 0U);
    }
    return min_node;
}

size_t minheap_size(const MinHeap *heap) {
    if (heap == NULL) {
        return 0U;
    }
    return heap->size;
}
