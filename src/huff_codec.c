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
    if (strcmp(input_path, output_path) == 0) {
        return false;
    }
    return true;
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
        BitWriter bw;
        bitwriter_init(&bw, out);

        uint8_t in_buf[HUFF_IO_BUF_SIZE];
        for (;;) {
            size_t nread = fread(in_buf, 1U, sizeof(in_buf), in);
            if (nread > 0U) {
                for (size_t i = 0U; i < nread; ++i) {
                    status = bitwriter_write_code(&bw, &codes.codes[in_buf[i]]);
                    if (status != HUFF_OK) {
                        goto cleanup;
                    }
                }
            }
            if (nread < sizeof(in_buf)) {
                if (ferror(in)) {
                    status = HUFF_ERR_IO_READ;
                    goto cleanup;
                }
                break;
            }
        }

        status = bitwriter_flush(&bw);
        if (status != HUFF_OK) {
            goto cleanup;
        }
        payload_bytes = bw.bytes_written;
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

    if (freq.total_bytes == 0U) {
        status = bitreader_verify_eof(&br);
        if (status != HUFF_OK) {
            goto cleanup;
        }
    } else if (freq.unique_symbols == 1U) {
        if (root == NULL || !root->is_leaf) {
            status = HUFF_ERR_CORRUPT_HEADER;
            goto cleanup;
        }
        status = bitreader_verify_eof(&br);
        if (status != HUFF_OK) {
            goto cleanup;
        }

        uint8_t out_buf[HUFF_IO_BUF_SIZE];
        memset(out_buf, root->symbol, sizeof(out_buf));

        uint64_t remaining = freq.total_bytes;
        while (remaining > 0U) {
            size_t chunk = (remaining > (uint64_t)sizeof(out_buf))
                               ? sizeof(out_buf)
                               : (size_t)remaining;
            status = write_all(out, out_buf, chunk);
            if (status != HUFF_OK) {
                goto cleanup;
            }
            remaining -= (uint64_t)chunk;
        }
    } else {
        if (root == NULL) {
            status = HUFF_ERR_CORRUPT_HEADER;
            goto cleanup;
        }

        uint8_t out_buf[HUFF_IO_BUF_SIZE];
        size_t out_pos = 0U;

        for (uint64_t decoded = 0U; decoded < freq.total_bytes; ++decoded) {
            const HuffNode *node = root;
            while (!node->is_leaf) {
                uint8_t bit = 0U;
                status = bitreader_read_bit(&br, &bit);
                if (status != HUFF_OK) {
                    goto cleanup;
                }
                node = (bit == 0U) ? node->left : node->right;
                if (node == NULL) {
                    status = HUFF_ERR_CORRUPT_STREAM;
                    goto cleanup;
                }
            }

            out_buf[out_pos++] = node->symbol;
            if (out_pos == sizeof(out_buf)) {
                status = write_all(out, out_buf, out_pos);
                if (status != HUFF_OK) {
                    goto cleanup;
                }
                out_pos = 0U;
            }
        }

        if (out_pos > 0U) {
            status = write_all(out, out_buf, out_pos);
            if (status != HUFF_OK) {
                goto cleanup;
            }
        }

        status = bitreader_verify_eof(&br);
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
