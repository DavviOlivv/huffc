#include "bitstream.h"
#include <string.h>

static HuffStatus bitwriter_flush_buffer(BitWriter *bw) {
    if (bw->buf_pos == 0U) {
        return HUFF_OK;
    }
    size_t written = fwrite(bw->buffer, 1U, bw->buf_pos, bw->fp);
    if (written != bw->buf_pos || ferror(bw->fp)) {
        return HUFF_ERR_IO_WRITE;
    }
    bw->bytes_written += (uint64_t)written;
    bw->buf_pos = 0U;
    return HUFF_OK;
}

static HuffStatus bitwriter_emit_byte(BitWriter *bw, uint8_t byte) {
    bw->buffer[bw->buf_pos++] = byte;
    if (bw->buf_pos == HUFF_IO_BUF_SIZE) {
        return bitwriter_flush_buffer(bw);
    }
    return HUFF_OK;
}

void bitwriter_init(BitWriter *bw, FILE *fp) {
    if (bw == NULL) {
        return;
    }
    memset(bw, 0, sizeof(*bw));
    bw->fp = fp;
}

HuffStatus bitwriter_write_bit(BitWriter *bw, uint8_t bit) {
    if (bw == NULL || bw->fp == NULL) {
        return HUFF_ERR_INVALID_ARG;
    }
    bw->bit_acc = (uint8_t)(((unsigned)bw->bit_acc << 1U) | (unsigned)(bit & 1U));
    bw->bit_count++;
    if (bw->bit_count == 8U) {
        uint8_t out_byte = bw->bit_acc;
        bw->bit_acc = 0U;
        bw->bit_count = 0U;
        return bitwriter_emit_byte(bw, out_byte);
    }
    return HUFF_OK;
}

HuffStatus bitwriter_write_code(BitWriter *bw, const HuffCode *code) {
    if (bw == NULL || bw->fp == NULL || code == NULL) {
        return HUFF_ERR_INVALID_ARG;
    }
    for (uint8_t i = 0U; i < code->length; ++i) {
        HuffStatus st = bitwriter_write_bit(bw, huff_code_get_bit(code, i));
        if (st != HUFF_OK) {
            return st;
        }
    }
    return HUFF_OK;
}

HuffStatus bitwriter_flush(BitWriter *bw) {
    if (bw == NULL || bw->fp == NULL) {
        return HUFF_ERR_INVALID_ARG;
    }
    if (bw->bit_count > 0U) {
        unsigned shift = 8U - (unsigned)bw->bit_count;
        uint8_t padded = (uint8_t)((unsigned)bw->bit_acc << shift);
        bw->bit_acc = 0U;
        bw->bit_count = 0U;
        HuffStatus st = bitwriter_emit_byte(bw, padded);
        if (st != HUFF_OK) {
            return st;
        }
    }
    return bitwriter_flush_buffer(bw);
}

void bitreader_init(BitReader *br, FILE *fp) {
    if (br == NULL) {
        return;
    }
    memset(br, 0, sizeof(*br));
    br->fp = fp;
}

HuffStatus bitreader_read_bit(BitReader *br, uint8_t *out_bit) {
    if (br == NULL || br->fp == NULL || out_bit == NULL) {
        return HUFF_ERR_INVALID_ARG;
    }

    if (br->bits_remaining == 0U) {
        if (br->buf_pos == br->buf_len) {
            size_t nread = fread(br->buffer, 1U, HUFF_IO_BUF_SIZE, br->fp);
            if (nread == 0U) {
                if (ferror(br->fp)) {
                    return HUFF_ERR_IO_READ;
                }
                return HUFF_ERR_CORRUPT_STREAM;
            }
            br->bytes_read += (uint64_t)nread;
            br->buf_pos = 0U;
            br->buf_len = nread;
        }
        br->current_byte = br->buffer[br->buf_pos++];
        br->bits_remaining = 8U;
    }

    *out_bit = (uint8_t)(((unsigned)br->current_byte >> 7U) & 1U);
    br->current_byte = (uint8_t)((unsigned)br->current_byte << 1U);
    br->bits_remaining--;
    return HUFF_OK;
}

HuffStatus bitreader_verify_eof(BitReader *br) {
    if (br == NULL || br->fp == NULL) {
        return HUFF_ERR_INVALID_ARG;
    }
    if (br->bits_remaining > 0U && br->current_byte != 0U) {
        return HUFF_ERR_CORRUPT_STREAM;
    }
    if (br->buf_pos < br->buf_len) {
        return HUFF_ERR_CORRUPT_STREAM;
    }

    uint8_t extra = 0U;
    size_t nread = fread(&extra, 1U, 1U, br->fp);
    if (ferror(br->fp)) {
        return HUFF_ERR_IO_READ;
    }
    if (nread != 0U) {
        return HUFF_ERR_CORRUPT_STREAM;
    }
    return HUFF_OK;
}
