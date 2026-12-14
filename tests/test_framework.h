#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define ASSERT_TRUE(cond)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "  [FAIL] %s:%d: assertion failed: %s\n",         \
                    __FILE__, __LINE__, #cond);                               \
            return 1;                                                         \
        }                                                                     \
    } while (0)

#define ASSERT_EQ_U64(expected, actual)                                       \
    do {                                                                      \
        uint64_t exp_val_ = (uint64_t)(expected);                             \
        uint64_t act_val_ = (uint64_t)(actual);                               \
        if (exp_val_ != act_val_) {                                           \
            fprintf(stderr,                                                   \
                    "  [FAIL] %s:%d: expected %" PRIu64 ", got %" PRIu64 "\n",\
                    __FILE__, __LINE__, exp_val_, act_val_);                  \
            return 1;                                                         \
        }                                                                     \
    } while (0)

#define ASSERT_EQ_INT(expected, actual)                                       \
    do {                                                                      \
        long long exp_val_ = (long long)(expected);                           \
        long long act_val_ = (long long)(actual);                             \
        if (exp_val_ != act_val_) {                                           \
            fprintf(stderr, "  [FAIL] %s:%d: expected %lld, got %lld\n",      \
                    __FILE__, __LINE__, exp_val_, act_val_);                  \
            return 1;                                                         \
        }                                                                     \
    } while (0)

#define RUN_TEST(fn)                                                          \
    do {                                                                      \
        g_tests_run++;                                                        \
        if ((fn)() != 0) {                                                    \
            g_tests_failed++;                                                 \
            fprintf(stderr, "FAIL: %s\n", #fn);                               \
        }                                                                     \
    } while (0)

#define TEST_SUMMARY(suite_name)                                              \
    do {                                                                      \
        printf("[%s] %d/%d tests passed\n", (suite_name),                     \
               g_tests_run - g_tests_failed, g_tests_run);                    \
        return (g_tests_failed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;           \
    } while (0)

#endif /* TEST_FRAMEWORK_H */
