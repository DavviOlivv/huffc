#include "bitstream.h"
#include "freq.h"
#include "header.h"
#include "huff_tree.h"
#include "minheap.h"
#include "test_framework.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int test_freq_empty_and_all_bytes(void) {
    FreqTable ft;
    freq_init(&ft);
    ASSERT_EQ_U64(0U, ft.total_bytes);
    ASSERT_EQ_INT(0, ft.unique_symbols);

    uint8_t all_bytes[256];
    for (size_t i = 0U; i < 256U; ++i) {
        all_bytes[i] = (uint8_t)i;
    }

    ASSERT_EQ_INT(HUFF_OK, freq_count_buffer(&ft, all_bytes, sizeof(all_bytes)));
    ASSERT_EQ_U64(256U, ft.total_bytes);
    ASSERT_EQ_INT(256, ft.unique_symbols);

    /* Accumulate a second buffer with repeated bytes */
    uint8_t extra[4] = {0x00U, 0x00U, 0xFFU, 0x7AU};
    ASSERT_EQ_INT(HUFF_OK, freq_count_buffer(&ft, extra, sizeof(extra)));
    ASSERT_EQ_U64(260U, ft.total_bytes);
    ASSERT_EQ_INT(256, ft.unique_symbols);
    ASSERT_EQ_U64(3U, ft.counts[0x00U]);
    ASSERT_EQ_U64(2U, ft.counts[0xFFU]);
    ASSERT_EQ_U64(2U, ft.counts[0x7AU]);
    ASSERT_EQ_U64(1U, ft.counts[0x01U]);
    return 0;
}

static int test_minheap_order_and_tie_break(void) {
    MinHeap *heap = minheap_create(6U);
    ASSERT_TRUE(heap != NULL);

    HuffNode *n1 = huff_node_create_leaf('c', 5U);
    HuffNode *n2 = huff_node_create_leaf('a', 5U);
    HuffNode *n3 = huff_node_create_leaf('b', 5U);
    HuffNode *n4 = huff_node_create_leaf('z', 2U);
    HuffNode *n5 = huff_node_create_leaf('m', 10U);
    ASSERT_TRUE(n1 && n2 && n3 && n4 && n5);

    ASSERT_EQ_INT(HUFF_OK, minheap_push(heap, n1));
    ASSERT_EQ_INT(HUFF_OK, minheap_push(heap, n2));
    ASSERT_EQ_INT(HUFF_OK, minheap_push(heap, n3));
    ASSERT_EQ_INT(HUFF_OK, minheap_push(heap, n4));
    ASSERT_EQ_INT(HUFF_OK, minheap_push(heap, n5));
    ASSERT_EQ_U64(5U, minheap_size(heap));

    HuffNode *p1 = minheap_pop(heap);
    HuffNode *p2 = minheap_pop(heap);
    HuffNode *p3 = minheap_pop(heap);
    HuffNode *p4 = minheap_pop(heap);
    HuffNode *p5 = minheap_pop(heap);

    ASSERT_EQ_INT('z', p1->symbol);
    ASSERT_EQ_INT('a', p2->symbol);
    ASSERT_EQ_INT('b', p3->symbol);
    ASSERT_EQ_INT('c', p4->symbol);
    ASSERT_EQ_INT('m', p5->symbol);
    ASSERT_TRUE(minheap_pop(heap) == NULL);

    huff_tree_destroy(p1);
    huff_tree_destroy(p2);
    huff_tree_destroy(p3);
    huff_tree_destroy(p4);
    huff_tree_destroy(p5);
    minheap_destroy(heap, false);
    return 0;
}

static int test_minheap_destroy_frees_remaining_nodes(void) {
    ASSERT_TRUE(minheap_create(0U) == NULL);
    ASSERT_TRUE(minheap_create(SIZE_MAX) == NULL);

    MinHeap *heap = minheap_create(4U);
    ASSERT_TRUE(heap != NULL);
    HuffNode *a = huff_node_create_leaf('x', 1U);
    HuffNode *b = huff_node_create_leaf('y', 2U);
    ASSERT_TRUE(a && b);
    ASSERT_EQ_INT(HUFF_OK, minheap_push(heap, a));
    ASSERT_EQ_INT(HUFF_OK, minheap_push(heap, b));
    minheap_destroy(heap, true);
    return 0;
}

static int codes_have_prefix_conflict(const HuffCode *a, const HuffCode *b) {
    uint8_t min_len = (a->length < b->length) ? a->length : b->length;
    for (uint8_t i = 0U; i < min_len; ++i) {
        if (huff_code_get_bit(a, i) != huff_code_get_bit(b, i)) {
            return 0;
        }
    }
    return 1;
}

static int test_huff_tree_empty_and_single(void) {
    FreqTable ft;
    freq_init(&ft);

    HuffNode *root = NULL;
    ASSERT_EQ_INT(HUFF_OK, huff_tree_build(&ft, &root));
    ASSERT_TRUE(root == NULL);

    HuffCodeTable table;
    ASSERT_EQ_INT(HUFF_OK, huff_codes_generate(root, &table));

    uint8_t single[10];
    memset(single, 'A', sizeof(single));
    ASSERT_EQ_INT(HUFF_OK, freq_count_buffer(&ft, single, sizeof(single)));
    ASSERT_EQ_INT(HUFF_OK, huff_tree_build(&ft, &root));
    ASSERT_TRUE(root != NULL);
    ASSERT_TRUE(root->is_leaf);
    ASSERT_EQ_INT('A', root->symbol);
    ASSERT_EQ_U64(10U, root->freq);

    ASSERT_EQ_INT(HUFF_OK, huff_codes_generate(root, &table));
    ASSERT_EQ_INT(0, table.codes[(uint8_t)'A'].length);

    huff_tree_destroy(root);

    /* Inconsistent FreqTable (unique_symbols mismatch) must be rejected */
    ft.unique_symbols = 2U;
    root = NULL;
    ASSERT_EQ_INT(HUFF_ERR_INVALID_ARG, huff_tree_build(&ft, &root));
    ASSERT_TRUE(root == NULL);
    return 0;
}

static int test_huff_tree_prefix_free_and_deep_codes(void) {
    /* 70-symbol Fibonacci-like frequency distribution triggers code lengths > 64 bits */
    FreqTable ft;
    freq_init(&ft);

    uint64_t f0 = 1U;
    uint64_t f1 = 1U;
    for (size_t i = 0U; i < 70U; ++i) {
        uint64_t freq_val = (i < 2U) ? 1U : (f0 + f1);
        if (i >= 2U) {
            f0 = f1;
            f1 = freq_val;
        }
        ft.counts[i] = freq_val;
        ft.total_bytes += freq_val;
        ft.unique_symbols++;
    }

    HuffNode *root = NULL;
    ASSERT_EQ_INT(HUFF_OK, huff_tree_build(&ft, &root));
    ASSERT_TRUE(root != NULL);

    HuffCodeTable table;
    ASSERT_EQ_INT(HUFF_OK, huff_codes_generate(root, &table));

    uint8_t max_len = 0U;
    for (size_t i = 0U; i < 70U; ++i) {
        ASSERT_TRUE(table.codes[i].length > 0U);
        if (table.codes[i].length > max_len) {
            max_len = table.codes[i].length;
        }
        for (size_t j = i + 1U; j < 70U; ++j) {
            ASSERT_EQ_INT(0, codes_have_prefix_conflict(&table.codes[i],
                                                        &table.codes[j]));
        }
    }
    ASSERT_TRUE(max_len > 64U);

    huff_tree_destroy(root);
    return 0;
}

static int test_bitstream_unaligned_lengths_and_eof(void) {
    const size_t lengths[] = {1U, 7U, 8U, 9U, 13U, 1000U};
    for (size_t case_idx = 0U; case_idx < sizeof(lengths) / sizeof(lengths[0]);
         ++case_idx) {
        size_t nbits = lengths[case_idx];
        FILE *fp = tmpfile();
        ASSERT_TRUE(fp != NULL);

        BitWriter bw;
        bitwriter_init(&bw, fp);
        for (size_t i = 0U; i < nbits; ++i) {
            uint8_t bit = (uint8_t)((i * 7U + case_idx) % 2U);
            ASSERT_EQ_INT(HUFF_OK, bitwriter_write_bit(&bw, bit));
        }
        ASSERT_EQ_INT(HUFF_OK, bitwriter_flush(&bw));
        ASSERT_EQ_U64((nbits + 7U) / 8U, bw.bytes_written);

        rewind(fp);
        BitReader br;
        bitreader_init(&br, fp);
        for (size_t i = 0U; i < nbits; ++i) {
            uint8_t expected = (uint8_t)((i * 7U + case_idx) % 2U);
            uint8_t actual = 0U;
            ASSERT_EQ_INT(HUFF_OK, bitreader_read_bit(&br, &actual));
            ASSERT_EQ_INT(expected, actual);
        }
        ASSERT_EQ_INT(HUFF_OK, bitreader_verify_eof(&br));
        fclose(fp);
    }

    /* Non-zero padding must fail verify_eof */
    FILE *fp_bad_pad = tmpfile();
    ASSERT_TRUE(fp_bad_pad != NULL);
    uint8_t bad_byte = 0x81U; /* bit 0 = 1, remaining 7 bits have LSB = 1 */
    ASSERT_EQ_U64(1U, fwrite(&bad_byte, 1U, 1U, fp_bad_pad));
    rewind(fp_bad_pad);

    BitReader br_pad;
    bitreader_init(&br_pad, fp_bad_pad);
    uint8_t bit = 0U;
    ASSERT_EQ_INT(HUFF_OK, bitreader_read_bit(&br_pad, &bit));
    ASSERT_EQ_INT(1, bit);
    ASSERT_EQ_INT(HUFF_ERR_CORRUPT_STREAM, bitreader_verify_eof(&br_pad));
    fclose(fp_bad_pad);

    /* Trailing extra byte must fail verify_eof */
    FILE *fp_trailing = tmpfile();
    ASSERT_TRUE(fp_trailing != NULL);
    uint8_t two_bytes[2] = {0xA0U, 0x00U};
    ASSERT_EQ_U64(2U, fwrite(two_bytes, 1U, 2U, fp_trailing));
    rewind(fp_trailing);

    BitReader br_trail;
    bitreader_init(&br_trail, fp_trailing);
    for (int i = 0; i < 3; ++i) {
        ASSERT_EQ_INT(HUFF_OK, bitreader_read_bit(&br_trail, &bit));
    }
    ASSERT_EQ_INT(HUFF_ERR_CORRUPT_STREAM, bitreader_verify_eof(&br_trail));
    fclose(fp_trailing);

    /* bitwriter_write_code must reject NULL fp even for 0-length code */
    BitWriter bw_null;
    bitwriter_init(&bw_null, NULL);
    HuffCode empty_code;
    memset(&empty_code, 0, sizeof(empty_code));
    ASSERT_EQ_INT(HUFF_ERR_INVALID_ARG, bitwriter_write_code(&bw_null, &empty_code));
    return 0;
}

static int expect_header_error(const uint8_t *buf, size_t len, HuffStatus expected) {
    FILE *fp = tmpfile();
    ASSERT_TRUE(fp != NULL);
    if (len > 0U && fwrite(buf, 1U, len, fp) != len) {
        fclose(fp);
        return 1;
    }
    rewind(fp);
    FreqTable parsed;
    HuffStatus actual = header_read(fp, &parsed, NULL);
    fclose(fp);
    ASSERT_EQ_INT(expected, actual);
    return 0;
}

static int test_header_roundtrip_and_validation(void) {
    FreqTable orig;
    freq_init(&orig);
    const uint8_t sample[] = {0x00U, 0x00U, 0x41U, 0xFFU, 0x41U, 0x7FU};
    ASSERT_EQ_INT(HUFF_OK, freq_count_buffer(&orig, sample, sizeof(sample)));

    FILE *fp = tmpfile();
    ASSERT_TRUE(fp != NULL);
    uint64_t written = 0U;
    ASSERT_EQ_INT(HUFF_OK, header_write(fp, &orig, &written));
    ASSERT_EQ_U64(16U + 4U * 9U, written);

    rewind(fp);
    FreqTable parsed;
    uint64_t read_bytes = 0U;
    ASSERT_EQ_INT(HUFF_OK, header_read(fp, &parsed, &read_bytes));
    ASSERT_EQ_U64(written, read_bytes);
    ASSERT_EQ_U64(orig.total_bytes, parsed.total_bytes);
    ASSERT_EQ_INT(orig.unique_symbols, parsed.unique_symbols);
    ASSERT_EQ_INT(0, memcmp(orig.counts, parsed.counts, sizeof(orig.counts)));
    fclose(fp);

    /* Inconsistent FreqTable must fail before writing any bytes */
    FreqTable bad_ft = orig;
    bad_ft.unique_symbols++;
    fp = tmpfile();
    ASSERT_TRUE(fp != NULL);
    ASSERT_EQ_INT(HUFF_ERR_INVALID_ARG, header_write(fp, &bad_ft, NULL));
    ASSERT_EQ_INT(0, ftell(fp));
    fclose(fp);

    /* Bad magic */
    uint8_t raw[16];
    memset(raw, 0, sizeof(raw));
    memcpy(raw, "NOPE", 4U);
    raw[4] = 1U;
    ASSERT_EQ_INT(0, expect_header_error(raw, sizeof(raw), HUFF_ERR_BAD_MAGIC));

    /* Unsupported version */
    memcpy(raw, "HUFF", 4U);
    raw[4] = 99U;
    ASSERT_EQ_INT(0, expect_header_error(raw, sizeof(raw), HUFF_ERR_UNSUPPORTED_VERSION));

    /* Non-zero flags */
    raw[4] = 1U;
    raw[5] = 1U;
    ASSERT_EQ_INT(0, expect_header_error(raw, sizeof(raw), HUFF_ERR_CORRUPT_HEADER));

    /* symbol_count > 256 */
    raw[5] = 0U;
    raw[6] = 0x01U;
    raw[7] = 0x01U; /* 257 LE */
    raw[8] = 1U;
    ASSERT_EQ_INT(0, expect_header_error(raw, sizeof(raw), HUFF_ERR_CORRUPT_HEADER));

    /* Truncated fixed header */
    ASSERT_EQ_INT(0, expect_header_error((const uint8_t *)"HUFF", 4U,
                                         HUFF_ERR_CORRUPT_HEADER));

    /* Duplicate symbol / zero-freq / sum mismatch */
    uint8_t dup_buf[16 + 18];
    memset(dup_buf, 0, sizeof(dup_buf));
    memcpy(dup_buf, "HUFF", 4U);
    dup_buf[4] = 1U;
    dup_buf[6] = 2U;  /* symbol_count = 2 */
    dup_buf[8] = 10U; /* original_size = 10 */
    dup_buf[16] = 'A';
    dup_buf[17] = 5U;
    dup_buf[25] = 'A'; /* duplicate symbol */
    dup_buf[26] = 5U;
    ASSERT_EQ_INT(0, expect_header_error(dup_buf, sizeof(dup_buf),
                                         HUFF_ERR_CORRUPT_HEADER));

    /* Zero frequency entry */
    dup_buf[25] = 'B';
    dup_buf[26] = 0U;
    ASSERT_EQ_INT(0, expect_header_error(dup_buf, sizeof(dup_buf),
                                         HUFF_ERR_CORRUPT_HEADER));

    /* Sum != original_size */
    dup_buf[26] = 4U; /* 5 + 4 != 10 */
    ASSERT_EQ_INT(0, expect_header_error(dup_buf, sizeof(dup_buf),
                                         HUFF_ERR_CORRUPT_HEADER));

    return 0;
}

int main(void) {
    RUN_TEST(test_freq_empty_and_all_bytes);
    RUN_TEST(test_minheap_order_and_tie_break);
    RUN_TEST(test_minheap_destroy_frees_remaining_nodes);
    RUN_TEST(test_huff_tree_empty_and_single);
    RUN_TEST(test_huff_tree_prefix_free_and_deep_codes);
    RUN_TEST(test_bitstream_unaligned_lengths_and_eof);
    RUN_TEST(test_header_roundtrip_and_validation);
    TEST_SUMMARY("test_unit");
}
