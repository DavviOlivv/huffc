#include "huff_codec.h"
#include "huff_error.h"
#include "test_framework.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_IN_PATH "build/test/tmp_input.bin"
#define TEST_HUFF_PATH "build/test/tmp_archive.huff"
#define TEST_OUT_PATH "build/test/tmp_output.bin"

static void cleanup_temp_files(void) {
    remove(TEST_IN_PATH);
    remove(TEST_HUFF_PATH);
    remove(TEST_OUT_PATH);
}

static bool file_exists(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (fp != NULL) {
        fclose(fp);
        return true;
    }
    return false;
}

static int write_buffer_to_file(const char *path, const uint8_t *data, size_t len) {
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        return 1;
    }
    if (len > 0U && fwrite(data, 1U, len, fp) != len) {
        fclose(fp);
        return 1;
    }
    if (fclose(fp) != 0) {
        return 1;
    }
    return 0;
}

static int read_file_to_buffer(const char *path, uint8_t **out_data, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        return 1;
    }
    if (fseek(fp, 0L, SEEK_END) != 0) {
        fclose(fp);
        return 1;
    }
    long sz = ftell(fp);
    if (sz < 0L || fseek(fp, 0L, SEEK_SET) != 0) {
        fclose(fp);
        return 1;
    }
    size_t len = (size_t)sz;
    uint8_t *buf = NULL;
    if (len > 0U) {
        buf = malloc(len);
        if (buf == NULL) {
            fclose(fp);
            return 1;
        }
        if (fread(buf, 1U, len, fp) != len) {
            free(buf);
            fclose(fp);
            return 1;
        }
    }
    fclose(fp);
    *out_data = buf;
    *out_len = len;
    return 0;
}

static int verify_roundtrip(const uint8_t *data, size_t len, HuffStats *comp_stats) {
    cleanup_temp_files();
    ASSERT_EQ_INT(0, write_buffer_to_file(TEST_IN_PATH, data, len));

    HuffStats c_stats = {0U, 0U};
    HuffStats d_stats = {0U, 0U};
    ASSERT_EQ_INT(HUFF_OK,
                  huff_compress_file(TEST_IN_PATH, TEST_HUFF_PATH, &c_stats));
    ASSERT_EQ_U64((uint64_t)len, c_stats.original_bytes);

    ASSERT_EQ_INT(HUFF_OK,
                  huff_decompress_file(TEST_HUFF_PATH, TEST_OUT_PATH, &d_stats));
    ASSERT_EQ_U64((uint64_t)len, d_stats.original_bytes);
    ASSERT_EQ_U64(c_stats.compressed_bytes, d_stats.compressed_bytes);

    uint8_t *restored = NULL;
    size_t restored_len = 0U;
    ASSERT_EQ_INT(0, read_file_to_buffer(TEST_OUT_PATH, &restored, &restored_len));
    ASSERT_EQ_U64((uint64_t)len, (uint64_t)restored_len);
    if (len > 0U) {
        ASSERT_TRUE(restored != NULL);
        ASSERT_EQ_INT(0, memcmp(data, restored, len));
    }
    free(restored);

    if (comp_stats != NULL) {
        *comp_stats = c_stats;
    }
    cleanup_temp_files();
    return 0;
}

static int test_roundtrip_empty(void) {
    HuffStats stats = {0U, 0U};
    ASSERT_EQ_INT(0, verify_roundtrip(NULL, 0U, &stats));
    ASSERT_EQ_U64(16U, stats.compressed_bytes);
    return 0;
}

static int test_roundtrip_one_byte(void) {
    const uint8_t zero = 0x00U;
    const uint8_t letter = (uint8_t)'Z';
    ASSERT_EQ_INT(0, verify_roundtrip(&zero, 1U, NULL));
    ASSERT_EQ_INT(0, verify_roundtrip(&letter, 1U, NULL));
    return 0;
}

static int test_roundtrip_single_repeated_byte(void) {
    uint8_t buf[500];
    memset(buf, 'a', sizeof(buf));
    HuffStats stats = {0U, 0U};
    ASSERT_EQ_INT(0, verify_roundtrip(buf, sizeof(buf), &stats));
    /* 16-byte fixed header + 1 * 9-byte entry + 0-byte payload = 25 bytes */
    ASSERT_EQ_U64(25U, stats.compressed_bytes);
    return 0;
}

static int test_roundtrip_repetitive_text(void) {
    const char *phrase =
        "Huffman coding compresses repetitive ASCII/UTF-8 text cleanly! Olá mundo. ";
    size_t phrase_len = strlen(phrase);
    size_t total_len = phrase_len * 40U;
    uint8_t *buf = malloc(total_len);
    ASSERT_TRUE(buf != NULL);
    for (size_t i = 0U; i < 40U; ++i) {
        memcpy(buf + i * phrase_len, phrase, phrase_len);
    }

    HuffStats stats = {0U, 0U};
    int rc = verify_roundtrip(buf, total_len, &stats);
    free(buf);
    ASSERT_EQ_INT(0, rc);
    ASSERT_TRUE(stats.compressed_bytes < stats.original_bytes);
    return 0;
}

static int test_roundtrip_all_256_bytes_and_large_binary(void) {
    /* All 256 byte values with varied frequencies */
    size_t max_len = (256U * 257U) / 2U;
    uint8_t *varied = malloc(max_len);
    ASSERT_TRUE(varied != NULL);
    size_t pos = 0U;
    for (size_t b = 0U; b < 256U; ++b) {
        for (size_t k = 0U; k <= b; ++k) {
            varied[pos++] = (uint8_t)b;
        }
    }
    int rc = verify_roundtrip(varied, pos, NULL);
    free(varied);
    ASSERT_EQ_INT(0, rc);

    /* 100 KiB deterministic pseudorandom binary data (> 64 KiB stream buffer) */
    const size_t large_len = 100U * 1024U;
    uint8_t *large = malloc(large_len);
    ASSERT_TRUE(large != NULL);
    uint32_t rng = 0x12345678U;
    for (size_t i = 0U; i < large_len; ++i) {
        rng = rng * 1664525U + 1013904223U;
        large[i] = (uint8_t)(rng >> 24U);
    }
    rc = verify_roundtrip(large, large_len, NULL);
    free(large);
    ASSERT_EQ_INT(0, rc);
    return 0;
}

static int test_roundtrip_padding_boundaries(void) {
    /* 2 symbols ('A' and 'B') produce 1-bit codes each; lengths 1..16 cover all bit remainders 0..7 */
    for (size_t len = 2U; len <= 16U; ++len) {
        uint8_t buf[16];
        for (size_t i = 0U; i < len; ++i) {
            buf[i] = (i % 2U == 0U) ? (uint8_t)'A' : (uint8_t)'B';
        }
        ASSERT_EQ_INT(0, verify_roundtrip(buf, len, NULL));
    }
    return 0;
}

static int test_error_and_corruption_cases(void) {
    cleanup_temp_files();

    /* Non-existent input */
    ASSERT_EQ_INT(HUFF_ERR_IO_OPEN,
                  huff_compress_file("build/test/does_not_exist.bin",
                                     TEST_HUFF_PATH, NULL));
    ASSERT_TRUE(!file_exists(TEST_HUFF_PATH));

    /* Unwritable output path */
    ASSERT_EQ_INT(0, write_buffer_to_file(TEST_IN_PATH, (const uint8_t *)"abc", 3U));
    ASSERT_EQ_INT(HUFF_ERR_IO_OPEN,
                  huff_compress_file(TEST_IN_PATH,
                                     "build/test/no_such_dir/out.huff", NULL));

    /* Same input and output path */
    ASSERT_EQ_INT(HUFF_ERR_INVALID_ARG,
                  huff_compress_file(TEST_IN_PATH, TEST_IN_PATH, NULL));
    ASSERT_EQ_INT(HUFF_ERR_INVALID_ARG,
                  huff_decompress_file(TEST_IN_PATH, TEST_IN_PATH, NULL));

    /* Create valid archive of 2 symbols ("AAB", payload = 1 byte with 5 zero-padding bits) */
    const uint8_t sample[3] = {'A', 'A', 'B'};
    ASSERT_EQ_INT(0, write_buffer_to_file(TEST_IN_PATH, sample, sizeof(sample)));
    ASSERT_EQ_INT(HUFF_OK,
                  huff_compress_file(TEST_IN_PATH, TEST_HUFF_PATH, NULL));

    uint8_t *archive = NULL;
    size_t archive_len = 0U;
    ASSERT_EQ_INT(0, read_file_to_buffer(TEST_HUFF_PATH, &archive, &archive_len));
    ASSERT_TRUE(archive_len > 16U);

    /* Corrupted magic */
    archive[0] = (uint8_t)'X';
    ASSERT_EQ_INT(0, write_buffer_to_file(TEST_HUFF_PATH, archive, archive_len));
    ASSERT_EQ_INT(HUFF_ERR_BAD_MAGIC,
                  huff_decompress_file(TEST_HUFF_PATH, TEST_OUT_PATH, NULL));
    ASSERT_TRUE(!file_exists(TEST_OUT_PATH));
    archive[0] = (uint8_t)'H';

    /* Unsupported version */
    archive[4] = 2U;
    ASSERT_EQ_INT(0, write_buffer_to_file(TEST_HUFF_PATH, archive, archive_len));
    ASSERT_EQ_INT(HUFF_ERR_UNSUPPORTED_VERSION,
                  huff_decompress_file(TEST_HUFF_PATH, TEST_OUT_PATH, NULL));
    ASSERT_TRUE(!file_exists(TEST_OUT_PATH));
    archive[4] = 1U;

    /* Truncated header */
    ASSERT_EQ_INT(0, write_buffer_to_file(TEST_HUFF_PATH, archive, 10U));
    ASSERT_EQ_INT(HUFF_ERR_CORRUPT_HEADER,
                  huff_decompress_file(TEST_HUFF_PATH, TEST_OUT_PATH, NULL));
    ASSERT_TRUE(!file_exists(TEST_OUT_PATH));

    /* Truncated payload */
    ASSERT_EQ_INT(0, write_buffer_to_file(TEST_HUFF_PATH, archive, archive_len - 1U));
    ASSERT_EQ_INT(HUFF_ERR_CORRUPT_STREAM,
                  huff_decompress_file(TEST_HUFF_PATH, TEST_OUT_PATH, NULL));
    ASSERT_TRUE(!file_exists(TEST_OUT_PATH));

    /* Non-zero padding bits in last byte */
    archive[archive_len - 1U] = (uint8_t)(archive[archive_len - 1U] | 0x01U);
    ASSERT_EQ_INT(0, write_buffer_to_file(TEST_HUFF_PATH, archive, archive_len));
    ASSERT_EQ_INT(HUFF_ERR_CORRUPT_STREAM,
                  huff_decompress_file(TEST_HUFF_PATH, TEST_OUT_PATH, NULL));
    ASSERT_TRUE(!file_exists(TEST_OUT_PATH));
    archive[archive_len - 1U] = (uint8_t)(archive[archive_len - 1U] & ~0x01U);

    /* Trailing extra byte appended */
    uint8_t *with_extra = malloc(archive_len + 1U);
    ASSERT_TRUE(with_extra != NULL);
    memcpy(with_extra, archive, archive_len);
    with_extra[archive_len] = 0x00U;
    ASSERT_EQ_INT(0, write_buffer_to_file(TEST_HUFF_PATH, with_extra, archive_len + 1U));
    ASSERT_EQ_INT(HUFF_ERR_CORRUPT_STREAM,
                  huff_decompress_file(TEST_HUFF_PATH, TEST_OUT_PATH, NULL));
    ASSERT_TRUE(!file_exists(TEST_OUT_PATH));

    free(with_extra);
    free(archive);
    cleanup_temp_files();
    return 0;
}

int main(void) {
    RUN_TEST(test_roundtrip_empty);
    RUN_TEST(test_roundtrip_one_byte);
    RUN_TEST(test_roundtrip_single_repeated_byte);
    RUN_TEST(test_roundtrip_repetitive_text);
    RUN_TEST(test_roundtrip_all_256_bytes_and_large_binary);
    RUN_TEST(test_roundtrip_padding_boundaries);
    RUN_TEST(test_error_and_corruption_cases);
    TEST_SUMMARY("test_integration");
}
