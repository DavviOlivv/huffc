#ifndef FREQ_H
#define FREQ_H

#include "huff_error.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define HUFF_ALPHABET_SIZE 256U

typedef struct {
    uint64_t counts[HUFF_ALPHABET_SIZE];
    uint64_t total_bytes;
    uint16_t unique_symbols;
} FreqTable;

void freq_init(FreqTable *table);
bool freq_is_valid(const FreqTable *table);
HuffStatus freq_count_buffer(FreqTable *table, const uint8_t *data, size_t len);
HuffStatus freq_count_stream(FreqTable *table, FILE *fp);

#endif /* FREQ_H */
