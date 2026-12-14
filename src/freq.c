#include "freq.h"
#include <string.h>

#define FREQ_STREAM_BUF_SIZE 8192U

void freq_init(FreqTable *table) {
    if (table == NULL) {
        return;
    }
    memset(table, 0, sizeof(*table));
}

bool freq_is_valid(const FreqTable *table) {
    if (table == NULL || table->unique_symbols > HUFF_ALPHABET_SIZE) {
        return false;
    }

    uint16_t actual_symbols = 0U;
    uint64_t sum = 0U;
    for (size_t s = 0U; s < HUFF_ALPHABET_SIZE; ++s) {
        if (table->counts[s] == 0U) {
            continue;
        }
        if (table->counts[s] > UINT64_MAX - sum) {
            return false;
        }
        sum += table->counts[s];
        actual_symbols++;
    }
    return actual_symbols == table->unique_symbols && sum == table->total_bytes;
}

HuffStatus freq_count_buffer(FreqTable *table, const uint8_t *data, size_t len) {
    if (table == NULL || (data == NULL && len > 0U)) {
        return HUFF_ERR_INVALID_ARG;
    }
    if ((uint64_t)len > UINT64_MAX - table->total_bytes) {
        return HUFF_ERR_INVALID_ARG;
    }

    for (size_t i = 0U; i < len; ++i) {
        uint8_t sym = data[i];
        if (table->counts[sym] == 0U) {
            table->unique_symbols++;
        }
        table->counts[sym]++;
    }
    table->total_bytes += (uint64_t)len;
    return HUFF_OK;
}

HuffStatus freq_count_stream(FreqTable *table, FILE *fp) {
    if (table == NULL || fp == NULL) {
        return HUFF_ERR_INVALID_ARG;
    }

    uint8_t buf[FREQ_STREAM_BUF_SIZE];
    for (;;) {
        size_t nread = fread(buf, 1U, sizeof(buf), fp);
        if (nread > 0U) {
            HuffStatus st = freq_count_buffer(table, buf, nread);
            if (st != HUFF_OK) {
                return st;
            }
        }
        if (nread < sizeof(buf)) {
            if (ferror(fp)) {
                return HUFF_ERR_IO_READ;
            }
            break;
        }
    }
    return HUFF_OK;
}
