#ifndef HUFF_TREE_H
#define HUFF_TREE_H

#include "freq.h"
#include "huff_error.h"
#include <stdbool.h>
#include <stdint.h>

#define HUFF_MAX_CODE_BITS 255U
#define HUFF_CODE_BYTES 32U

typedef struct HuffNode {
    uint64_t freq;
    uint8_t symbol;
    uint8_t min_symbol;
    bool is_leaf;
    struct HuffNode *left;
    struct HuffNode *right;
} HuffNode;

typedef struct {
    uint8_t bits[HUFF_CODE_BYTES];
    uint8_t length;
} HuffCode;

typedef struct {
    HuffCode codes[HUFF_ALPHABET_SIZE];
} HuffCodeTable;

static inline uint8_t huff_code_get_bit(const HuffCode *code, uint8_t index) {
    return (uint8_t)(((unsigned)code->bits[index / 8U] >> (7U - (index % 8U))) & 1U);
}

HuffNode *huff_node_create_leaf(uint8_t symbol, uint64_t freq);
HuffNode *huff_node_create_internal(HuffNode *left, HuffNode *right);
HuffStatus huff_tree_build(const FreqTable *freq, HuffNode **out_root);
void huff_tree_destroy(HuffNode *root);
HuffStatus huff_codes_generate(const HuffNode *root, HuffCodeTable *table);

#endif /* HUFF_TREE_H */
