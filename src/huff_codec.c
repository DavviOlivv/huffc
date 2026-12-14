#include "huff_codec.h"
#include "bitstream.h"
#include "freq.h"
#include "header.h"
#include "huff_tree.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static bool validate_paths(const char *input_path, const char *output_path) {
    if (input_path == NULL || output_path == NULL) {
        return false;
    }
    if (input_path[0] == '\0' || output_path[0] == '\0') {
        return false;
    }
    return strcmp(input_path, output_path) != 0;
}

static HuffStatus write_all(FILE *fp, const uint8_t *buf, size_t len) {
    if (len == 0U) {
        return HUFF_OK;
    }
    size_t written = fwrite(buf, 1U, len, fp);
    if (written != len || ferror(fp)) {
        return HUFF_ERR_IO_WRITE;
    }
    return HUFF_OK;
}

static HuffStatus encode_stream(FILE *in, FILE *out, const HuffCodeTable *codes,
                                uint64_t expected_bytes,
                                uint64_t *out_payload_bytes) {
    BitWriter bw;
    bitwriter_init(&bw, out);

    uint8_t in_buf[HUFF_IO_BUF_SIZE];
    uint64_t encoded_bytes = 0U;

    for (;;) {
        size_t nread = fread(in_buf, 1U, sizeof(in_buf), in);
        if (nread > 0U) {
            if ((uint64_t)nread > expected_bytes - encoded_bytes) {
                return HUFF_ERR_IO_READ;
            }
            for (size_t i = 0U; i < nread; ++i) {
                const HuffCode *code = &codes->codes[in_buf[i]];
                if (code->length == 0U) {
                    return HUFF_ERR_IO_READ;
                }
                HuffStatus st = bitwriter_write_code(&bw, code);
                if (st != HUFF_OK) {
                    return st;
                }
            }
            encoded_bytes += (uint64_t)nread;
        }
        if (nread < sizeof(in_buf)) {
            if (ferror(in)) {
                return HUFF_ERR_IO_READ;
            }
            break;
        }
    }

    if (encoded_bytes != expected_bytes) {
        return HUFF_ERR_IO_READ;
    }

    HuffStatus st = bitwriter_flush(&bw);
    if (st != HUFF_OK) {
        return st;
    }

    *out_payload_bytes = bw.bytes_written;
    return HUFF_OK;
}

static HuffStatus decode_single_symbol(FILE *out, uint8_t symbol, uint64_t count) {
    uint8_t out_buf[HUFF_IO_BUF_SIZE];
    memset(out_buf, symbol, sizeof(out_buf));

    uint64_t remaining = count;
    while (remaining > 0U) {
        size_t chunk = (remaining > (uint64_t)sizeof(out_buf))
                           ? sizeof(out_buf)
                           : (size_t)remaining;
        HuffStatus st = write_all(out, out_buf, chunk);
        if (st != HUFF_OK) {
            return st;
        }
        remaining -= (uint64_t)chunk;
    }
    return HUFF_OK;
}

static HuffStatus decode_stream(BitReader *br, FILE *out, const HuffNode *root,
                                uint64_t total_bytes) {
    uint8_t out_buf[HUFF_IO_BUF_SIZE];
    size_t out_pos = 0U;

    for (uint64_t decoded = 0U; decoded < total_bytes; ++decoded) {
        const HuffNode *node = root;
        while (!node->is_leaf) {
            uint8_t bit = 0U;
            HuffStatus st = bitreader_read_bit(br, &bit);
            if (st != HUFF_OK) {
                return st;
            }
            node = (bit == 0U) ? node->left : node->right;
            if (node == NULL) {
                return HUFF_ERR_CORRUPT_STREAM;
            }
        }

        out_buf[out_pos++] = node->symbol;
        if (out_pos == sizeof(out_buf)) {
            HuffStatus st = write_all(out, out_buf, out_pos);
            if (st != HUFF_OK) {
                return st;
            }
            out_pos = 0U;
        }
    }

    return write_all(out, out_buf, out_pos);
}

HuffStatus huff_compress_file(const char *input_path, const char *output_path,
                              HuffStats *out_stats) {
    if (!validate_paths(input_path, output_path)) {
        return HUFF_ERR_INVALID_ARG;
    }

    HuffStatus status = HUFF_OK;
    FILE *in = NULL;
    FILE *out = NULL;
    HuffNode *root = NULL;
    bool output_created = false;

    in = fopen(input_path, "rb");
    if (in == NULL) {
        status = HUFF_ERR_IO_OPEN;
        goto cleanup;
    }

    FreqTable freq;
    freq_init(&freq);
    status = freq_count_stream(&freq, in);
    if (status != HUFF_OK) {
        goto cleanup;
    }

    status = huff_tree_build(&freq, &root);
    if (status != HUFF_OK) {
        goto cleanup;
    }

    HuffCodeTable codes;
    status = huff_codes_generate(root, &codes);
    if (status != HUFF_OK) {
        goto cleanup;
    }

    if (fseek(in, 0L, SEEK_SET) != 0) {
        status = HUFF_ERR_IO_READ;
        goto cleanup;
    }

    out = fopen(output_path, "wb");
    if (out == NULL) {
        status = HUFF_ERR_IO_OPEN;
        goto cleanup;
    }
    output_created = true;

    uint64_t header_bytes = 0U;
    status = header_write(out, &freq, &header_bytes);
    if (status != HUFF_OK) {
        goto cleanup;
    }

    uint64_t payload_bytes = 0U;
    if (freq.unique_symbols > 1U) {
        status = encode_stream(in, out, &codes, freq.total_bytes, &payload_bytes);
        if (status != HUFF_OK) {
            goto cleanup;
        }
    }

    if (fclose(out) != 0) {
        out = NULL;
        status = HUFF_ERR_IO_WRITE;
        goto cleanup;
    }
    out = NULL;

    if (out_stats != NULL) {
        out_stats->original_bytes = freq.total_bytes;
        out_stats->compressed_bytes = header_bytes + payload_bytes;
    }

cleanup:
    huff_tree_destroy(root);
    if (in != NULL) {
        fclose(in);
    }
    if (out != NULL) {
        fclose(out);
    }
    if (status != HUFF_OK && output_created) {
        remove(output_path);
    }
    return status;
}

HuffStatus huff_decompress_file(const char *input_path, const char *output_path,
                                HuffStats *out_stats) {
    if (!validate_paths(input_path, output_path)) {
        return HUFF_ERR_INVALID_ARG;
    }

    HuffStatus status = HUFF_OK;
    FILE *in = NULL;
    FILE *out = NULL;
    HuffNode *root = NULL;
    bool output_created = false;

    in = fopen(input_path, "rb");
    if (in == NULL) {
        status = HUFF_ERR_IO_OPEN;
        goto cleanup;
    }

    FreqTable freq;
    uint64_t header_bytes = 0U;
    status = header_read(in, &freq, &header_bytes);
    if (status != HUFF_OK) {
        goto cleanup;
    }

    status = huff_tree_build(&freq, &root);
    if (status != HUFF_OK) {
        goto cleanup;
    }

    out = fopen(output_path, "wb");
    if (out == NULL) {
        status = HUFF_ERR_IO_OPEN;
        goto cleanup;
    }
    output_created = true;

    BitReader br;
    bitreader_init(&br, in);

    if (freq.unique_symbols == 1U) {
        if (root == NULL || !root->is_leaf) {
            status = HUFF_ERR_CORRUPT_HEADER;
            goto cleanup;
        }
        status = bitreader_verify_eof(&br);
        if (status == HUFF_OK) {
            status = decode_single_symbol(out, root->symbol, freq.total_bytes);
        }
    } else if (freq.total_bytes > 0U) {
        if (root == NULL) {
            status = HUFF_ERR_CORRUPT_HEADER;
            goto cleanup;
        }
        status = decode_stream(&br, out, root, freq.total_bytes);
        if (status == HUFF_OK) {
            status = bitreader_verify_eof(&br);
        }
    } else {
        status = bitreader_verify_eof(&br);
    }

    if (status != HUFF_OK) {
        goto cleanup;
    }

    if (fclose(out) != 0) {
        out = NULL;
        status = HUFF_ERR_IO_WRITE;
        goto cleanup;
    }
    out = NULL;

    if (out_stats != NULL) {
        out_stats->original_bytes = freq.total_bytes;
        out_stats->compressed_bytes = header_bytes + br.bytes_read;
    }

cleanup:
    huff_tree_destroy(root);
    if (in != NULL) {
        fclose(in);
    }
    if (out != NULL) {
        fclose(out);
    }
    if (status != HUFF_OK && output_created) {
        remove(output_path);
    }
    return status;
}
