#ifndef HUFF_CODEC_H
#define HUFF_CODEC_H

#include "huff_error.h"
#include <stdint.h>

typedef struct {
    uint64_t original_bytes;
    uint64_t compressed_bytes;
} HuffStats;

HuffStatus huff_compress_file(const char *input_path, const char *output_path,
                              HuffStats *out_stats);
HuffStatus huff_decompress_file(const char *input_path, const char *output_path,
                                HuffStats *out_stats);

#endif /* HUFF_CODEC_H */
