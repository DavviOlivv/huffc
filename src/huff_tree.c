#include "huff_tree.h"
#include "minheap.h"
#include <stdlib.h>
#include <string.h>

HuffNode *huff_node_create_leaf(uint8_t symbol, uint64_t freq) {
    HuffNode *node = malloc(sizeof(*node));
    if (node == NULL) {
        return NULL;
    }
    node->freq = freq;
    node->symbol = symbol;
    node->min_symbol = symbol;
    node->is_leaf = true;
    node->left = NULL;
    node->right = NULL;
    return node;
}

HuffNode *huff_node_create_internal(HuffNode *left, HuffNode *right) {
    if (left == NULL || right == NULL) {
        return NULL;
    }
    if (left->freq > UINT64_MAX - right->freq) {
        return NULL;
    }
    HuffNode *node = malloc(sizeof(*node));
    if (node == NULL) {
        return NULL;
    }
    node->freq = left->freq + right->freq;
    node->symbol = 0U;
    node->min_symbol =
        (left->min_symbol < right->min_symbol) ? left->min_symbol : right->min_symbol;
    node->is_leaf = false;
    node->left = left;
    node->right = right;
    return node;
}

HuffStatus huff_tree_build(const FreqTable *freq, HuffNode **out_root) {
    if (out_root == NULL || !freq_is_valid(freq)) {
        return HUFF_ERR_INVALID_ARG;
    }

    *out_root = NULL;
    if (freq->unique_symbols == 0U) {
        return HUFF_OK;
    }

    MinHeap *heap = minheap_create((size_t)freq->unique_symbols);
    if (heap == NULL) {
        return HUFF_ERR_ALLOC;
    }

    for (size_t s = 0U; s < HUFF_ALPHABET_SIZE; ++s) {
        if (freq->counts[s] == 0U) {
            continue;
        }
        HuffNode *leaf = huff_node_create_leaf((uint8_t)s, freq->counts[s]);
        if (leaf == NULL) {
            minheap_destroy(heap, true);
            return HUFF_ERR_ALLOC;
        }
        HuffStatus st = minheap_push(heap, leaf);
        if (st != HUFF_OK) {
            huff_tree_destroy(leaf);
            minheap_destroy(heap, true);
            return st;
        }
    }

    if (minheap_size(heap) == 0U) {
        minheap_destroy(heap, true);
        return HUFF_ERR_INVALID_ARG;
    }

    while (minheap_size(heap) > 1U) {
        HuffNode *left = minheap_pop(heap);
        HuffNode *right = minheap_pop(heap);
        HuffNode *parent = huff_node_create_internal(left, right);
        if (parent == NULL) {
            huff_tree_destroy(left);
            huff_tree_destroy(right);
            minheap_destroy(heap, true);
            return HUFF_ERR_ALLOC;
        }
        HuffStatus st = minheap_push(heap, parent);
        if (st != HUFF_OK) {
            huff_tree_destroy(parent);
            minheap_destroy(heap, true);
            return st;
        }
    }

    *out_root = minheap_pop(heap);
    minheap_destroy(heap, false);
    return HUFF_OK;
}

void huff_tree_destroy(HuffNode *root) {
    if (root == NULL) {
        return;
    }
    huff_tree_destroy(root->left);
    huff_tree_destroy(root->right);
    free(root);
}

static void huff_code_set_bit(HuffCode *code, uint8_t index, uint8_t bit) {
    size_t byte_idx = (size_t)index / 8U;
    unsigned bit_pos = 7U - ((unsigned)index % 8U);
    if (bit != 0U) {
        code->bits[byte_idx] = (uint8_t)(code->bits[byte_idx] | (1U << bit_pos));
    } else {
        code->bits[byte_idx] = (uint8_t)(code->bits[byte_idx] & ~(1U << bit_pos));
    }
}

static HuffStatus generate_codes_dfs(const HuffNode *node, HuffCode *current,
                                     HuffCodeTable *table) {
    if (node == NULL) {
        return HUFF_ERR_INVALID_ARG;
    }
    if (node->is_leaf) {
        table->codes[node->symbol] = *current;
        return HUFF_OK;
    }
    if (current->length >= HUFF_MAX_CODE_BITS) {
        return HUFF_ERR_INVALID_ARG;
    }

    uint8_t depth = current->length;
    current->length = (uint8_t)(depth + 1U);

    huff_code_set_bit(current, depth, 0U);
    HuffStatus st = generate_codes_dfs(node->left, current, table);
    if (st != HUFF_OK) {
        return st;
    }

    huff_code_set_bit(current, depth, 1U);
    st = generate_codes_dfs(node->right, current, table);
    if (st != HUFF_OK) {
        return st;
    }

    huff_code_set_bit(current, depth, 0U);
    current->length = depth;
    return HUFF_OK;
}

HuffStatus huff_codes_generate(const HuffNode *root, HuffCodeTable *table) {
    if (table == NULL) {
        return HUFF_ERR_INVALID_ARG;
    }
    memset(table, 0, sizeof(*table));

    if (root == NULL) {
        return HUFF_OK;
    }
    if (root->is_leaf) {
        table->codes[root->symbol].length = 0U;
        return HUFF_OK;
    }

    HuffCode current;
    memset(&current, 0, sizeof(current));
    return generate_codes_dfs(root, &current, table);
}
