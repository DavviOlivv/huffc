#include "header.h"
#include <stdbool.h>
#include <string.h>

static void write_u16_le(uint8_t *dst, uint16_t val) {
    dst[0] = (uint8_t)(val & 0xFFU);
    dst[1] = (uint8_t)((val >> 8U) & 0xFFU);
}

static void write_u64_le(uint8_t *dst, uint64_t val) {
    for (size_t i = 0U; i < 8U; ++i) {
        dst[i] = (uint8_t)((val >> (8U * (unsigned)i)) & 0xFFU);
    }
}

static uint16_t read_u16_le(const uint8_t *src) {
    return (uint16_t)((uint16_t)src[0] | ((uint16_t)src[1] << 8U));
}

static uint64_t read_u64_le(const uint8_t *src) {
    uint64_t val = 0U;
    for (size_t i = 0U; i < 8U; ++i) {
        val |= ((uint64_t)src[i]) << (8U * (unsigned)i);
    }
    return val;
}

HuffStatus header_write(FILE *fp, const FreqTable *freq, uint64_t *out_bytes_written) {
    if (fp == NULL || freq == NULL || freq->unique_symbols > HUFF_ALPHABET_SIZE) {
        return HUFF_ERR_INVALID_ARG;
    }

    uint8_t fixed[HUFF_HEADER_FIXED_SIZE];
    fixed[0] = (uint8_t)'H';
    fixed[1] = (uint8_t)'U';
    fixed[2] = (uint8_t)'F';
    fixed[3] = (uint8_t)'F';
    fixed[4] = HUFF_HEADER_VERSION;
    fixed[5] = 0U;
    write_u16_le(&fixed[6], freq->unique_symbols);
    write_u64_le(&fixed[8], freq->total_bytes);

    if (fwrite(fixed, 1U, sizeof(fixed), fp) != sizeof(fixed) || ferror(fp)) {
        return HUFF_ERR_IO_WRITE;
    }

    uint64_t total_written = (uint64_t)sizeof(fixed);
    uint16_t written_symbols = 0U;

    for (size_t s = 0U; s < HUFF_ALPHABET_SIZE; ++s) {
        if (freq->counts[s] == 0U) {
            continue;
        }
        uint8_t entry[HUFF_HEADER_ENTRY_SIZE];
        entry[0] = (uint8_t)s;
        write_u64_le(&entry[1], freq->counts[s]);
        if (fwrite(entry, 1U, sizeof(entry), fp) != sizeof(entry) || ferror(fp)) {
            return HUFF_ERR_IO_WRITE;
        }
        total_written += (uint64_t)sizeof(entry);
        written_symbols++;
    }

    if (written_symbols != freq->unique_symbols) {
        return HUFF_ERR_INVALID_ARG;
    }

    if (out_bytes_written != NULL) {
        *out_bytes_written = total_written;
    }
    return HUFF_OK;
}

HuffStatus header_read(FILE *fp, FreqTable *out_freq, uint64_t *out_bytes_read) {
    if (fp == NULL || out_freq == NULL) {
        return HUFF_ERR_INVALID_ARG;
    }

    freq_init(out_freq);

    uint8_t fixed[HUFF_HEADER_FIXED_SIZE];
    size_t nread = fread(fixed, 1U, sizeof(fixed), fp);
    if (ferror(fp)) {
        return HUFF_ERR_IO_READ;
    }
    if (nread != sizeof(fixed)) {
        return HUFF_ERR_CORRUPT_HEADER;
    }

    if (fixed[0] != (uint8_t)'H' || fixed[1] != (uint8_t)'U' ||
        fixed[2] != (uint8_t)'F' || fixed[3] != (uint8_t)'F') {
        return HUFF_ERR_BAD_MAGIC;
    }
    if (fixed[4] != HUFF_HEADER_VERSION) {
        return HUFF_ERR_UNSUPPORTED_VERSION;
    }
    if (fixed[5] != 0U) {
        return HUFF_ERR_CORRUPT_HEADER;
    }

    uint16_t symbol_count = read_u16_le(&fixed[6]);
    uint64_t original_size = read_u64_le(&fixed[8]);

    if (symbol_count > HUFF_ALPHABET_SIZE) {
        return HUFF_ERR_CORRUPT_HEADER;
    }
    if ((symbol_count == 0U && original_size != 0U) ||
        (symbol_count > 0U && original_size == 0U)) {
        return HUFF_ERR_CORRUPT_HEADER;
    }

    bool seen[HUFF_ALPHABET_SIZE];
    memset(seen, 0, sizeof(seen));

    uint64_t sum = 0U;
    uint64_t total_read = (uint64_t)sizeof(fixed);

    for (uint16_t i = 0U; i < symbol_count; ++i) {
        uint8_t entry[HUFF_HEADER_ENTRY_SIZE];
        size_t enread = fread(entry, 1U, sizeof(entry), fp);
        if (ferror(fp)) {
            return HUFF_ERR_IO_READ;
        }
        if (enread != sizeof(entry)) {
            return HUFF_ERR_CORRUPT_HEADER;
        }

        uint8_t sym = entry[0];
        uint64_t count = read_u64_le(&entry[1]);

        if (count == 0U || seen[sym]) {
            return HUFF_ERR_CORRUPT_HEADER;
        }
        if (count > UINT64_MAX - sum) {
            return HUFF_ERR_CORRUPT_HEADER;
        }

        seen[sym] = true;
        out_freq->counts[sym] = count;
        sum += count;
        total_read += (uint64_t)sizeof(entry);
    }

    if (sum != original_size) {
        return HUFF_ERR_CORRUPT_HEADER;
    }

    out_freq->total_bytes = original_size;
    out_freq->unique_symbols = symbol_count;

    if (out_bytes_read != NULL) {
        *out_bytes_read = total_read;
    }
    return HUFF_OK;
}
