#ifndef BITSTREAM_H
#define BITSTREAM_H

#include "huff_error.h"
#include "huff_tree.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define HUFF_IO_BUF_SIZE 65536U

typedef struct {
    FILE *fp;
    uint8_t buffer[HUFF_IO_BUF_SIZE];
    size_t buf_pos;
    uint8_t bit_acc;
    uint8_t bit_count;
    uint64_t bytes_written;
} BitWriter;

typedef struct {
    FILE *fp;
    uint8_t buffer[HUFF_IO_BUF_SIZE];
    size_t buf_pos;
    size_t buf_len;
    uint8_t current_byte;
    uint8_t bits_remaining;
    uint64_t bytes_read;
} BitReader;

void bitwriter_init(BitWriter *bw, FILE *fp);
HuffStatus bitwriter_write_bit(BitWriter *bw, uint8_t bit);
HuffStatus bitwriter_write_code(BitWriter *bw, const HuffCode *code);
HuffStatus bitwriter_flush(BitWriter *bw);

void bitreader_init(BitReader *br, FILE *fp);
HuffStatus bitreader_read_bit(BitReader *br, uint8_t *out_bit);
HuffStatus bitreader_verify_eof(BitReader *br);

#endif /* BITSTREAM_H */
