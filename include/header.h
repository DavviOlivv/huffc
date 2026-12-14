#ifndef HEADER_H
#define HEADER_H

#include "freq.h"
#include "huff_error.h"
#include <stdint.h>
#include <stdio.h>

#define HUFF_HEADER_MAGIC_LEN 4U
#define HUFF_HEADER_VERSION 1U
#define HUFF_HEADER_FIXED_SIZE 16U
#define HUFF_HEADER_ENTRY_SIZE 9U

HuffStatus header_write(FILE *fp, const FreqTable *freq, uint64_t *out_bytes_written);
HuffStatus header_read(FILE *fp, FreqTable *out_freq, uint64_t *out_bytes_read);

#endif /* HEADER_H */
