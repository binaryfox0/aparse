/*
 * Copyright (c) 2011-2021 Scott Vokes <vokes.s@gmail.com>
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

/**
 * @file greatest.h
 * @brief A C testing system contained in 1 header file.
 */

#ifndef GREATEST_H
/** @brief Macro GREATEST_H. */
#define GREATEST_H

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* clang-format off */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

/** @brief Set to 0 to disable all use of setjmp/longjmp. */
#ifndef GREATEST_USE_LONGJMP
/** @brief Macro GREATEST_USE_LONGJMP. */
#define GREATEST_USE_LONGJMP 0
#endif

#if GREATEST_USE_LONGJMP
#include <setjmp.h>
#endif

/** @brief Set to 0 to disable all use of time.h / clock(). */
#ifndef GREATEST_USE_TIME
#if defined(__EMSCRIPTEN__)
/** @brief Macro GREATEST_USE_TIME. */
#define GREATEST_USE_TIME 0
#else
/** @brief Macro GREATEST_USE_TIME. */
#define GREATEST_USE_TIME 1
#endif
#endif

#if GREATEST_USE_TIME
#include <time.h>
#endif

#if defined(_MSC_VER) && _MSC_VER >= 1400
#include <crtdbg.h>
#endif
/* clang-format on */

#ifdef _MSC_VER
/** @brief Loop condition for single-pass do-while macros without C4127. */
#define GREATEST_WHILE_0 ((void)0, 0)
/** @brief Conditional wrapper to avoid C4127 on constant expressions. */
#define GREATEST_COND(C) ((void)0, (C))
#else
/** @brief Loop condition for single-pass do-while macros. */
#define GREATEST_WHILE_0 0
/** @brief Conditional wrapper for assertions. */
#define GREATEST_COND(C) (C)
#endif

/** @brief Major version number of greatest. */
#define GREATEST_VERSION_MAJOR 1
/** @brief Minor version number of greatest. */
#define GREATEST_VERSION_MINOR 5
/** @brief Patch version number of greatest. */
#define GREATEST_VERSION_PATCH 0

/* A unit testing system for C, contained in 1 file.
 * It doesn't use dynamic allocation or depend on anything
 * beyond ANSI C89.
 *
 * An up-to-date version can be found at:
 *     https://github.com/silentbicycle/greatest/
 */

/*********************************************************************
 * Minimal test runner template
 *********************************************************************/
#if 0

#include "greatest.h"

TEST foo_should_foo(void) {
    PASS();
}

static void setup_cb(void *data) {
    printf("setup callback for each test case\n");
}

static void teardown_cb(void *data) {
    printf("teardown callback for each test case\n");
}

SUITE(suite) {
    /* Optional setup/teardown callbacks which will be run before/after
     * every test case. If using a test suite, they will be cleared when
     * the suite finishes. */
    SET_SETUP(setup_cb, voidp_to_callback_data);
    SET_TEARDOWN(teardown_cb, voidp_to_callback_data);

    RUN_TEST(foo_should_foo);
}

/* Add definitions that need to be in the test runner's main file. */
GREATEST_MAIN_DEFS();

/* Set up, run suite(s) of tests, report pass/fail/skip stats. */
enum greatest_err run_tests(int *out_passed) {
    GREATEST_INIT();            /* init. greatest internals */
    /* List of suites to run (if any). */
    RUN_SUITE(suite);

    /* Tests can also be run directly, without using test suites. */
    RUN_TEST(foo_should_foo);

    GREATEST_PRINT_REPORT();          /* display results */
    return greatest_all_passed(out_passed);
}

/* main(), for a standalone command-line test runner.
 * This replaces run_tests above, and adds command line option
 * handling and exiting with a pass/fail status. */
int main(int argc, char **argv) {
    GREATEST_MAIN_BEGIN();      /* init & parse command-line args */
    RUN_SUITE(suite);
    GREATEST_MAIN_END();        /* display results */
}

#endif
/*********************************************************************/

/***********
 * Options *
 ***********/

/** @brief Default column width for non-verbose output. */
#ifndef GREATEST_DEFAULT_WIDTH
/** @brief Macro GREATEST_DEFAULT_WIDTH. */
#define GREATEST_DEFAULT_WIDTH 72
#endif

/** @brief FILE *, for test logging. */
#ifndef GREATEST_STDOUT
/** @brief Macro GREATEST_STDOUT. */
#define GREATEST_STDOUT stdout
#endif

/** @brief Remove GREATEST_ prefix from most commonly used symbols? */
#ifndef GREATEST_USE_ABBREVS
/** @brief Macro GREATEST_USE_ABBREVS. */
#define GREATEST_USE_ABBREVS 1
#endif

/**
 * @brief Make it possible to replace fprintf with another
 * function with the same interface.
 */
#ifndef GREATEST_FPRINTF
#if defined(_MSC_VER)
/** @brief Macro GREATEST_FPRINTF. */
#define GREATEST_FPRINTF fprintf_s
#else
/** @brief Macro GREATEST_FPRINTF. */
#define GREATEST_FPRINTF fprintf
#endif
#endif

/**
 * @brief Make it possible to replace printf with another
 * function with the same interface.
 */
#ifndef GREATEST_PRINTF
#if defined(_MSC_VER)
/** @brief Macro GREATEST_PRINTF. */
#define GREATEST_PRINTF printf_s
#else
/** @brief Macro GREATEST_PRINTF. */
#define GREATEST_PRINTF printf
#endif
#endif

#if defined(_MSC_VER)
/** @brief Safe CRT wrapper for memcpy. */
#define GREATEST_MEMCPY(DEST, DEST_SZ, SRC, COUNT)                             \
  memcpy_s((DEST), (DEST_SZ), (SRC), (COUNT))
#else
/** @brief Standard C89 fallback for memcpy. */
#define GREATEST_MEMCPY(DEST, DEST_SZ, SRC, COUNT)                             \
  ((void)(DEST_SZ), memcpy((DEST), (SRC), (COUNT)))
#endif

/** @brief Floating point type, for ASSERT_IN_RANGE. */
#ifndef GREATEST_FLOAT
/** @brief Macro GREATEST_FLOAT. */
#define GREATEST_FLOAT double
/** @brief Printf format string for GREATEST_FLOAT. */
#define GREATEST_FLOAT_FMT "%g"
#endif

#if defined(_MSC_VER)
/** @brief Format specifier for signed int. */
#define GREATEST_INT_FMT "%d"
/** @brief Format specifier for unsigned int. */
#define GREATEST_UINT_FMT "%u"
/** @brief Format specifier for signed long. */
#define GREATEST_LONG_FMT "%ld"
/** @brief Format specifier for unsigned long. */
#define GREATEST_ULONG_FMT "%lu"
/** @brief Format specifier for signed 64-bit integer. */
#define GREATEST_INT64_FMT "%I64d"
/** @brief Format specifier for unsigned 64-bit integer. */
#define GREATEST_UINT64_FMT "%I64u"
/** @brief Format specifier for size_t. */
#define GREATEST_SIZE_FMT "%Iu"
#else
/** @brief Format specifier for signed int. */
#define GREATEST_INT_FMT "%d"
/** @brief Format specifier for unsigned int. */
#define GREATEST_UINT_FMT "%u"
/** @brief Format specifier for signed long. */
#define GREATEST_LONG_FMT "%ld"
/** @brief Format specifier for unsigned long. */
#define GREATEST_ULONG_FMT "%lu"
/** @brief Format specifier for signed 64-bit integer. */
#define GREATEST_INT64_FMT "%lld"
/** @brief Format specifier for unsigned 64-bit integer. */
#define GREATEST_UINT64_FMT "%llu"
/** @brief Format specifier for size_t. */
#define GREATEST_SIZE_FMT "%lu"
#endif

/** @brief Size of buffer for test name + optional '_' separator and suffix. */
#ifndef GREATEST_TESTNAME_BUF_SIZE
/** @brief Macro GREATEST_TESTNAME_BUF_SIZE. */
#define GREATEST_TESTNAME_BUF_SIZE 128
#endif

/*********
 * Types *
 *********/

/** @brief Info for the current running suite. */
typedef struct greatest_suite_info {
  /** @brief Number of tests executed in the suite. */
  unsigned int tests_run;
  /** @brief Number of passing tests in the suite. */
  unsigned int passed;
  /** @brief Number of failing tests in the suite. */
  unsigned int failed;
  /** @brief Number of skipped tests in the suite. */
  unsigned int skipped;

#if GREATEST_USE_TIME
  /** @brief Timer timestamp before running suite. */
  clock_t pre_suite;
  /** @brief Timer timestamp after running suite. */
  clock_t post_suite;
  /** @brief Timer timestamp before running individual test. */
  clock_t pre_test;
  /** @brief Timer timestamp after running individual test. */
  clock_t post_test;
#endif
} greatest_suite_info;

/** @brief Type for a suite function. */
typedef void greatest_suite_cb(void);

/**
 * @brief Type for setup callback. If non-NULL, this will be run
 * before each test case and passed the pointer to its additional data.
 */
typedef void greatest_setup_cb(void *udata);

/**
 * @brief Type for teardown callback. If non-NULL, this will be run
 * after each test case and passed the pointer to its additional data.
 */
typedef void greatest_teardown_cb(void *udata);

/**
 * @brief Type for an equality comparison between two pointers of the same type.
 * Should return non-0 if equal, otherwise 0.
 * UDATA is a closure value, passed through from ASSERT_EQUAL_T[m].
 */
typedef int greatest_equal_cb(const void *expd, const void *got, void *udata);

/**
 * @brief Type for a callback that prints a value pointed to by T.
 * Return value has the same meaning as printf's.
 * UDATA is a closure value, passed through from ASSERT_EQUAL_T[m].
 */
typedef int greatest_printf_cb(const void *t, void *udata);

/**
 * @brief Callbacks for an arbitrary type; needed for type-specific
 * comparisons via GREATEST_ASSERT_EQUAL_T[m].
 */
typedef struct greatest_type_info {
  /** @brief Equality comparison callback. */
  greatest_equal_cb *equal;
  /** @brief Value printing callback. */
  greatest_printf_cb *print;
} greatest_type_info;

/** @brief Environment struct for raw memory comparison and hexdump printing. */
typedef struct greatest_memory_cmp_env {
  /** @brief Pointer to expected memory buffer. */
  const unsigned char *exp;
  /** @brief Pointer to actual memory buffer. */
  const unsigned char *got;
  /** @brief Number of bytes to compare. */
  size_t size;
} greatest_memory_cmp_env;

/** @brief Callbacks for string type. */
extern greatest_type_info greatest_type_info_string;
/** @brief Callbacks for raw memory type. */
extern greatest_type_info greatest_type_info_memory;

/** @brief Behavioral flags for the test runner. */
typedef enum greatest_flag_t {
  /** @brief Stop runner after first failure. */
  GREATEST_FLAG_FIRST_FAIL = 0x01,
  /** @brief List suites and tests without running them. */
  GREATEST_FLAG_LIST_ONLY = 0x02,
  /** @brief Call abort() on first failure. */
  GREATEST_FLAG_ABORT_ON_FAIL = 0x04
} greatest_flag_t;

/** @brief Internal state for a PRNG, used to shuffle test order. */
struct greatest_prng {
  /** @brief Use random ordering? */
  unsigned char random_order;
  /** @brief Is random ordering initialized? */
  unsigned char initialized;
  /** @brief Explicit padding for alignment. */
  unsigned char pad_0[6];
  /** @brief PRNG state. */
  unsigned long state;
  /** @brief How many tests, this pass. */
  unsigned long count;
  /** @brief Total number of tests. */
  unsigned long count_ceil;
  /** @brief Total tests run. */
  unsigned long count_run;
  /** @brief LCG multiplier. */
  unsigned long a;
  /** @brief LCG increment. */
  unsigned long c;
  /** @brief LCG modulus, based on count_ceil. */
  unsigned long m;
};

/** @brief Struct containing all test runner state. */
typedef struct greatest_run_info {
  /** @brief Bitmask of greatest_flag_t values. */
  unsigned char flags;
  /** @brief Verbosity level. */
  unsigned char verbosity;
  /** @brief Guard for nested RUN_TEST calls. */
  unsigned char running_test;
  /** @brief Require exact name match for filters. */
  unsigned char exact_name_match;

  /** @brief Total test count. */
  unsigned int tests_run;

  /** @brief Currently running test suite. */
  greatest_suite_info suite;

  /** @brief Overall pass count. */
  unsigned int passed;
  /** @brief Overall fail count. */
  unsigned int failed;
  /** @brief Overall skip count. */
  unsigned int skipped;
  /** @brief Overall assertion count. */
  unsigned int assertions;

  /** @brief Line number of the most recent failure. */
  unsigned int fail_line;
  /** @brief Cached pass status for GREATEST_MAIN_END. */
  int all_passed;
  /** @brief File name of the most recent failure. */
  const char *fail_file;
  /** @brief Message associated with the most recent test result. */
  const char *msg;

  /** @brief Current setup hook. */
  greatest_setup_cb *setup;
  /** @brief User data for setup hook. */
  void *setup_udata;
  /** @brief Current teardown hook. */
  greatest_teardown_cb *teardown;
  /** @brief User data for teardown hook. */
  void *teardown_udata;

  /** @brief Current column for ".....s...F"-style output. */
  unsigned int col;
  /** @brief Maximum column width for non-verbose output. */
  unsigned int width;

  /** @brief Only run a specific suite. */
  const char *suite_filter;
  /** @brief Only run a specific test. */
  const char *test_filter;
  /** @brief Exclude matching tests. */
  const char *test_exclude;
  /** @brief Optional suffix printed with test name. */
  const char *name_suffix;
  /** @brief Buffer holding formatted test name and suffix. */
  char name_buf[GREATEST_TESTNAME_BUF_SIZE];

  /** @brief PRNG state: 0 for suites, 1 for tests. */
  struct greatest_prng prng[2];

#if GREATEST_USE_TIME
  /** @brief Overall start timer. */
  clock_t begin;
  /** @brief Overall end timer. */
  clock_t end;
#endif

#if GREATEST_USE_LONGJMP
  /** @brief Explicit padding before jmp_buf. */
  int pad_jmp_buf;
  /** @brief Explicit alignment padding. */
  unsigned char pad_2[4];
  /** @brief Jump destination for FAIL_WITH_LONGJMP. */
  jmp_buf jump_dest;
#endif
} greatest_run_info;

/** @brief Summary report struct populated by greatest_get_report(). */
struct greatest_report_t {
  /** @brief Overall pass count. */
  unsigned int passed;
  /** @brief Overall fail count. */
  unsigned int failed;
  /** @brief Overall skip count. */
  unsigned int skipped;
  /** @brief Overall assertion count. */
  unsigned int assertions;
};

/**
 * @brief Global var for the current testing context.
 * Initialized by GREATEST_MAIN_DEFS().
 */
extern greatest_run_info greatest_info;

/** @brief Type for ASSERT_ENUM_EQ's ENUM_STR argument. */
typedef const char *greatest_enum_str_fun(int value);

/** @brief General error enumeration. */
enum greatest_err {
  /** @brief Operation succeeded. */
  GREATEST_ERR_SUCCESS = 0,
  /** @brief Operation failed. */
  GREATEST_ERR_FAILURE = 1
};

/**********************
 * Exported functions *
 **********************/

/**
 * @brief Internal pre-test hook that checks filters, shuffling, and runs setup.
 * @param name Name of the test being considered.
 * @param out_should_run Output flag set to 1 if test should run, 0 otherwise.
 * @return GREATEST_ERR_SUCCESS on success.
 */
enum greatest_err greatest_test_pre(const char *name, int *out_should_run);

/**
 * @brief Internal post-test hook that runs teardown and records test result.
 * @param res Result code from the test (pass, fail, or skip).
 */
void greatest_test_post(int res);

/**
 * @brief Internal helper for GREATEST_ASSERT_EQUAL_Tm.
 * @param expd Pointer to expected value.
 * @param got Pointer to actual value.
 * @param type_info Type comparison and print callbacks.
 * @param udata Arbitrary user closure data.
 * @param out_eq Output flag set to non-zero if equal, 0 otherwise.
 * @return GREATEST_ERR_SUCCESS on success.
 */
enum greatest_err greatest_do_assert_equal_t(const void *expd, const void *got,
                                             greatest_type_info *type_info,
                                             void *udata, int *out_eq);

/**
 * @brief Initialize first pass (counting pass) of PRNG shuffler.
 * @param id PRNG index (0 for suites, 1 for tests).
 */
void greatest_prng_init_first_pass(int id);

/**
 * @brief Initialize second pass (execution pass) of PRNG shuffler.
 * @param id PRNG index (0 for suites, 1 for tests).
 * @param seed Seed value for the linear congruential generator.
 * @param out_success Output flag set to 1 if initialized, 0 if count is 0.
 * @return GREATEST_ERR_SUCCESS on success.
 */
enum greatest_err greatest_prng_init_second_pass(int id, unsigned long seed,
                                                 int *out_success);

/**
 * @brief Step the PRNG to the next valid index.
 * @param id PRNG index (0 for suites, 1 for tests).
 */
void greatest_prng_step(int id);

/**
 * @brief Register a setup callback to run before each test in the suite.
 * @param cb Setup callback function pointer.
 * @param udata User data pointer passed to callback.
 */
void GREATEST_SET_SETUP_CB(greatest_setup_cb *cb, void *udata);

/**
 * @brief Register a teardown callback to run after each test in the suite.
 * @param cb Teardown callback function pointer.
 * @param udata User data pointer passed to callback.
 */
void GREATEST_SET_TEARDOWN_CB(greatest_teardown_cb *cb, void *udata);

/**
 * @brief Initialize greatest global runner state.
 */
void GREATEST_INIT(void);

/**
 * @brief Print summary report of passes, failures, skips, and assertions.
 */
void GREATEST_PRINT_REPORT(void);

/**
 * @brief Check whether all executed tests passed (0 failures).
 * @param out_passed Output flag set to 1 if no failures occurred, 0 otherwise.
 * @return GREATEST_ERR_SUCCESS on success.
 */
enum greatest_err greatest_all_passed(int *out_passed);

/**
 * @brief Set substring filter for suite names.
 * @param filter Suite name filter string.
 */
void greatest_set_suite_filter(const char *filter);

/**
 * @brief Set substring filter for test names.
 * @param filter Test name filter string.
 */
void greatest_set_test_filter(const char *filter);

/**
 * @brief Set substring exclusion filter for test names.
 * @param filter Test name exclusion string.
 */
void greatest_set_test_exclude(const char *filter);

/**
 * @brief Require exact name matches for suite and test filters.
 */
void greatest_set_exact_name_match(void);

/**
 * @brief Stop running further tests after the first failure.
 */
void greatest_stop_at_first_fail(void);

/**
 * @brief Call abort() immediately when a test fails.
 */
void greatest_abort_on_fail(void);

/**
 * @brief List matching tests without executing them.
 */
void greatest_list_only(void);

/**
 * @brief Copy overall pass, fail, skip, and assertion counts into report.
 * @param report Pointer to report structure to populate.
 */
void greatest_get_report(struct greatest_report_t *report);

/**
 * @brief Retrieve the current verbosity level.
 * @param out_verbosity Output pointer receiving the verbosity level.
 * @return GREATEST_ERR_SUCCESS on success.
 */
enum greatest_err greatest_get_verbosity(unsigned int *out_verbosity);

/**
 * @brief Set the runner verbosity level.
 * @param verbosity Verbosity level (0 for concise dots, >0 for verbose).
 */
void greatest_set_verbosity(unsigned int verbosity);

/**
 * @brief Enable a behavioral flag in greatest_info.
 * @param flag Flag bit to enable.
 */
void greatest_set_flag(greatest_flag_t flag);

/**
 * @brief Set a suffix to append to the next executed test's name.
 * @param suffix Null-terminated suffix string.
 */
void greatest_set_test_suffix(const char *suffix);

/********************
 * Language Support *
 ********************/

/* If __VA_ARGS__ (C99) is supported, allow parametric testing
 * without needing to manually manage the argument struct. */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 19901L
/** @brief Macro GREATEST_VA_ARGS. */
#define GREATEST_VA_ARGS
#elif defined(_MSC_VER) && _MSC_VER >= 1800
/** @brief Macro GREATEST_VA_ARGS. */
#define GREATEST_VA_ARGS
#endif

/**********
 * Macros *
 **********/

/**
 * @brief Define a suite. (The duplication is intentional -- it eliminates
 * a warning from -Wmissing-declarations.)
 */
#define GREATEST_SUITE(NAME)                                                   \
  void NAME(void);                                                             \
  void NAME(void)

/** @brief Declare a suite, provided by another compilation unit. */
#define GREATEST_SUITE_EXTERN(NAME) void NAME(void)

/**
 * @brief Start defining a test function.
 * The arguments are not included, to allow parametric testing.
 */
#define GREATEST_TEST static enum greatest_test_res

/** @brief PASS/FAIL/SKIP result from a test. Used internally. */
typedef enum greatest_test_res {
  /** @brief Test passed. */
  GREATEST_TEST_RES_PASS = 0,
  /** @brief Test failed. */
  GREATEST_TEST_RES_FAIL = -1,
  /** @brief Test was skipped. */
  GREATEST_TEST_RES_SKIP = 1
} greatest_test_res;

/** @brief Run a suite. */
#define GREATEST_RUN_SUITE(S_NAME) greatest_run_suite(S_NAME, #S_NAME)

/** @brief Run a test in the current suite. */
#define GREATEST_RUN_TEST(TEST)                                                \
  do {                                                                         \
    int greatest_should_run = 0;                                               \
    if (greatest_test_pre(#TEST, &greatest_should_run) ==                      \
            GREATEST_ERR_SUCCESS &&                                            \
        greatest_should_run == 1) {                                            \
      enum greatest_test_res res = GREATEST_SAVE_CONTEXT();                    \
      if (res == GREATEST_TEST_RES_PASS) {                                     \
        res = TEST();                                                          \
      }                                                                        \
      greatest_test_post(res);                                                 \
    }                                                                          \
  } while (GREATEST_WHILE_0)

/** @brief Ignore a test, don't warn about it being unused. */
#define GREATEST_IGNORE_TEST(TEST) (void)TEST

/** @brief Run a test in the current suite with one void * argument,
 * which can be a pointer to a struct with multiple arguments. */
#define GREATEST_RUN_TEST1(TEST, ENV)                                          \
  do {                                                                         \
    int greatest_should_run = 0;                                               \
    if (greatest_test_pre(#TEST, &greatest_should_run) ==                      \
            GREATEST_ERR_SUCCESS &&                                            \
        greatest_should_run == 1) {                                            \
      enum greatest_test_res res = GREATEST_SAVE_CONTEXT();                    \
      if (res == GREATEST_TEST_RES_PASS) {                                     \
        res = TEST(ENV);                                                       \
      }                                                                        \
      greatest_test_post(res);                                                 \
    }                                                                          \
  } while (GREATEST_WHILE_0)

#ifdef GREATEST_VA_ARGS
/** @brief Macro GREATEST_RUN_TESTp. */
#define GREATEST_RUN_TESTp(TEST, ...)                                          \
  do {                                                                         \
    int greatest_should_run = 0;                                               \
    if (greatest_test_pre(#TEST, &greatest_should_run) ==                      \
            GREATEST_ERR_SUCCESS &&                                            \
        greatest_should_run == 1) {                                            \
      enum greatest_test_res res = GREATEST_SAVE_CONTEXT();                    \
      if (res == GREATEST_TEST_RES_PASS) {                                     \
        res = TEST(__VA_ARGS__);                                               \
      }                                                                        \
      greatest_test_post(res);                                                 \
    }                                                                          \
  } while (GREATEST_WHILE_0)
#endif

/** @brief Check if the test runner is in verbose mode. */
#define GREATEST_IS_VERBOSE() ((greatest_info.verbosity) > 0)
/** @brief Macro GREATEST_LIST_ONLY. */
#define GREATEST_LIST_ONLY() (greatest_info.flags & GREATEST_FLAG_LIST_ONLY)
/** @brief Macro GREATEST_FIRST_FAIL. */
#define GREATEST_FIRST_FAIL() (greatest_info.flags & GREATEST_FLAG_FIRST_FAIL)
/** @brief Macro GREATEST_ABORT_ON_FAIL. */
#define GREATEST_ABORT_ON_FAIL()                                               \
  (greatest_info.flags & GREATEST_FLAG_ABORT_ON_FAIL)
/** @brief Macro GREATEST_FAILURE_ABORT. */
#define GREATEST_FAILURE_ABORT()                                               \
  (GREATEST_FIRST_FAIL() &&                                                    \
   (greatest_info.suite.failed > 0 || greatest_info.failed > 0))

/** @brief Message-less forms of tests defined below. */
#define GREATEST_PASS() GREATEST_PASSm(NULL)
/** @brief Macro GREATEST_FAIL. */
#define GREATEST_FAIL() GREATEST_FAILm(NULL)
/** @brief Macro GREATEST_SKIP. */
#define GREATEST_SKIP() GREATEST_SKIPm(NULL)
/** @brief Macro GREATEST_ASSERT. */
#define GREATEST_ASSERT(COND) GREATEST_ASSERTm(#COND, COND)
/** @brief Macro GREATEST_ASSERT_OR_LONGJMP. */
#define GREATEST_ASSERT_OR_LONGJMP(COND)                                       \
  GREATEST_ASSERT_OR_LONGJMPm(#COND, COND)
/** @brief Macro GREATEST_ASSERT_FALSE. */
#define GREATEST_ASSERT_FALSE(COND) GREATEST_ASSERT_FALSEm(#COND, COND)
/** @brief Macro GREATEST_ASSERT_EQ. */
#define GREATEST_ASSERT_EQ(EXP, GOT)                                           \
  GREATEST_ASSERT_EQm(#EXP " != " #GOT, EXP, GOT)
/** @brief Macro GREATEST_ASSERT_NEQ. */
#define GREATEST_ASSERT_NEQ(EXP, GOT)                                          \
  GREATEST_ASSERT_NEQm(#EXP " == " #GOT, EXP, GOT)
/** @brief Macro GREATEST_ASSERT_GT. */
#define GREATEST_ASSERT_GT(EXP, GOT)                                           \
  GREATEST_ASSERT_GTm(#EXP " <= " #GOT, EXP, GOT)
/** @brief Macro GREATEST_ASSERT_GTE. */
#define GREATEST_ASSERT_GTE(EXP, GOT)                                          \
  GREATEST_ASSERT_GTEm(#EXP " < " #GOT, EXP, GOT)
/** @brief Macro GREATEST_ASSERT_LT. */
#define GREATEST_ASSERT_LT(EXP, GOT)                                           \
  GREATEST_ASSERT_LTm(#EXP " >= " #GOT, EXP, GOT)
/** @brief Macro GREATEST_ASSERT_LTE. */
#define GREATEST_ASSERT_LTE(EXP, GOT)                                          \
  GREATEST_ASSERT_LTEm(#EXP " > " #GOT, EXP, GOT)
/** @brief Macro GREATEST_ASSERT_EQ_FMT. */
#define GREATEST_ASSERT_EQ_FMT(EXP, GOT, FMT)                                  \
  GREATEST_ASSERT_EQ_FMTm(#EXP " != " #GOT, EXP, GOT, FMT)
/** @brief Macro GREATEST_ASSERT_IN_RANGE. */
#define GREATEST_ASSERT_IN_RANGE(EXP, GOT, TOL)                                \
  GREATEST_ASSERT_IN_RANGEm(#EXP " != " #GOT " +/- " #TOL, EXP, GOT, TOL)
/** @brief Macro GREATEST_ASSERT_EQUAL_T. */
#define GREATEST_ASSERT_EQUAL_T(EXP, GOT, TYPE_INFO, UDATA)                    \
  GREATEST_ASSERT_EQUAL_Tm(#EXP " != " #GOT, EXP, GOT, TYPE_INFO, UDATA)
/** @brief Macro GREATEST_ASSERT_STR_EQ. */
#define GREATEST_ASSERT_STR_EQ(EXP, GOT)                                       \
  GREATEST_ASSERT_STR_EQm(#EXP " != " #GOT, EXP, GOT)
/** @brief Macro GREATEST_ASSERT_STRN_EQ. */
#define GREATEST_ASSERT_STRN_EQ(EXP, GOT, SIZE)                                \
  GREATEST_ASSERT_STRN_EQm(#EXP " != " #GOT, EXP, GOT, SIZE)
/** @brief Macro GREATEST_ASSERT_MEM_EQ. */
#define GREATEST_ASSERT_MEM_EQ(EXP, GOT, SIZE)                                 \
  GREATEST_ASSERT_MEM_EQm(#EXP " != " #GOT, EXP, GOT, SIZE)
/** @brief Macro GREATEST_ASSERT_ENUM_EQ. */
#define GREATEST_ASSERT_ENUM_EQ(EXP, GOT, ENUM_STR)                            \
  GREATEST_ASSERT_ENUM_EQm(#EXP " != " #GOT, EXP, GOT, ENUM_STR)

/* The following forms take an additional message argument first,
 * to be displayed by the test runner. */

/** @brief Fail if a condition is not true, with message. */
#define GREATEST_ASSERTm(MSG, COND)                                            \
  do {                                                                         \
    greatest_info.assertions++;                                                \
    if (GREATEST_COND(!(COND))) {                                              \
      GREATEST_FAILm(MSG);                                                     \
    }                                                                          \
  } while (GREATEST_WHILE_0)

/** @brief Fail if a condition is not true, longjmping out of test. */
#define GREATEST_ASSERT_OR_LONGJMPm(MSG, COND)                                 \
  do {                                                                         \
    greatest_info.assertions++;                                                \
    if (GREATEST_COND(!(COND))) {                                              \
      GREATEST_FAIL_WITH_LONGJMPm(MSG);                                        \
    }                                                                          \
  } while (GREATEST_WHILE_0)

/** @brief Fail if a condition is not false, with message. */
#define GREATEST_ASSERT_FALSEm(MSG, COND)                                      \
  do {                                                                         \
    greatest_info.assertions++;                                                \
    if (GREATEST_COND(COND)) {                                                 \
      GREATEST_FAILm(MSG);                                                     \
    }                                                                          \
  } while (GREATEST_WHILE_0)

/** @brief Internal macro for relational assertions */
#define GREATEST__REL(REL, MSG, EXP, GOT)                                      \
  do {                                                                         \
    greatest_info.assertions++;                                                \
    if (GREATEST_COND(!((EXP)REL(GOT)))) {                                     \
      GREATEST_FAILm(MSG);                                                     \
    }                                                                          \
  } while (GREATEST_WHILE_0)

/** @brief Fail if EXP is not ==, !=, >, <, >=, or <= to GOT. */
#define GREATEST_ASSERT_EQm(MSG, E, G) GREATEST__REL(==, MSG, E, G)
/** @brief Macro GREATEST_ASSERT_NEQm. */
#define GREATEST_ASSERT_NEQm(MSG, E, G) GREATEST__REL(!=, MSG, E, G)
/** @brief Macro GREATEST_ASSERT_GTm. */
#define GREATEST_ASSERT_GTm(MSG, E, G) GREATEST__REL(>, MSG, E, G)
/** @brief Macro GREATEST_ASSERT_GTEm. */
#define GREATEST_ASSERT_GTEm(MSG, E, G) GREATEST__REL(>=, MSG, E, G)
/** @brief Macro GREATEST_ASSERT_LTm. */
#define GREATEST_ASSERT_LTm(MSG, E, G) GREATEST__REL(<, MSG, E, G)
/** @brief Macro GREATEST_ASSERT_LTEm. */
#define GREATEST_ASSERT_LTEm(MSG, E, G) GREATEST__REL(<=, MSG, E, G)

/** @brief Fail if EXP != GOT (equality comparison by ==).
 * Warning: FMT, EXP, and GOT will be evaluated more
 * than once on failure. */
#define GREATEST_ASSERT_EQ_FMTm(MSG, EXP, GOT, FMT)                            \
  do {                                                                         \
    greatest_info.assertions++;                                                \
    if ((EXP) != (GOT)) {                                                      \
      GREATEST_FPRINTF(GREATEST_STDOUT, "\nExpected: ");                       \
      GREATEST_FPRINTF(GREATEST_STDOUT, FMT, EXP);                             \
      GREATEST_FPRINTF(GREATEST_STDOUT, "\n     Got: ");                       \
      GREATEST_FPRINTF(GREATEST_STDOUT, FMT, GOT);                             \
      GREATEST_FPRINTF(GREATEST_STDOUT, "\n");                                 \
      GREATEST_FAILm(MSG);                                                     \
    }                                                                          \
  } while (GREATEST_WHILE_0)

/** @brief Fail if EXP is not equal to GOT, printing enum IDs. */
#define GREATEST_ASSERT_ENUM_EQm(MSG, EXP, GOT, ENUM_STR)                      \
  do {                                                                         \
    int greatest_EXP = (int)(EXP);                                             \
    int greatest_GOT = (int)(GOT);                                             \
    greatest_enum_str_fun *greatest_ENUM_STR = ENUM_STR;                       \
    if (greatest_EXP != greatest_GOT) {                                        \
      GREATEST_FPRINTF(GREATEST_STDOUT, "\nExpected: %s",                      \
                       greatest_ENUM_STR(greatest_EXP));                       \
      GREATEST_FPRINTF(GREATEST_STDOUT, "\n     Got: %s\n",                    \
                       greatest_ENUM_STR(greatest_GOT));                       \
      GREATEST_FAILm(MSG);                                                     \
    }                                                                          \
  } while (GREATEST_WHILE_0)

/** @brief Fail if GOT not in range of EXP +|- TOL. */
#define GREATEST_ASSERT_IN_RANGEm(MSG, EXP, GOT, TOL)                          \
  do {                                                                         \
    GREATEST_FLOAT greatest_EXP = (EXP);                                       \
    GREATEST_FLOAT greatest_GOT = (GOT);                                       \
    GREATEST_FLOAT greatest_TOL = (TOL);                                       \
    greatest_info.assertions++;                                                \
    if ((greatest_EXP > greatest_GOT &&                                        \
         greatest_EXP - greatest_GOT > greatest_TOL) ||                        \
        (greatest_EXP < greatest_GOT &&                                        \
         greatest_GOT - greatest_EXP > greatest_TOL)) {                        \
      GREATEST_FPRINTF(GREATEST_STDOUT,                                        \
                       "\nExpected: " GREATEST_FLOAT_FMT                       \
                       " +/- " GREATEST_FLOAT_FMT                              \
                       "\n     Got: " GREATEST_FLOAT_FMT "\n",                 \
                       greatest_EXP, greatest_TOL, greatest_GOT);              \
      GREATEST_FAILm(MSG);                                                     \
    }                                                                          \
  } while (GREATEST_WHILE_0)

/** @brief Fail if EXP is not equal to GOT, according to strcmp. */
#define GREATEST_ASSERT_STR_EQm(MSG, EXP, GOT)                                 \
  do {                                                                         \
    GREATEST_ASSERT_EQUAL_Tm(MSG, EXP, GOT, &greatest_type_info_string, NULL); \
  } while (GREATEST_WHILE_0)

/** @brief Fail if EXP is not equal to GOT, according to strncmp. */
#define GREATEST_ASSERT_STRN_EQm(MSG, EXP, GOT, SIZE)                          \
  do {                                                                         \
    size_t size = SIZE;                                                        \
    GREATEST_ASSERT_EQUAL_Tm(MSG, EXP, GOT, &greatest_type_info_string,        \
                             &size);                                           \
  } while (GREATEST_WHILE_0)

/** @brief Fail if EXP is not equal to GOT, according to memcmp. */
#define GREATEST_ASSERT_MEM_EQm(MSG, EXP, GOT, SIZE)                           \
  do {                                                                         \
    greatest_memory_cmp_env env;                                               \
    env.exp = (const unsigned char *)EXP;                                      \
    env.got = (const unsigned char *)GOT;                                      \
    env.size = SIZE;                                                           \
    GREATEST_ASSERT_EQUAL_Tm(MSG, env.exp, env.got,                            \
                             &greatest_type_info_memory, &env);                \
  } while (GREATEST_WHILE_0)

/** @brief Fail if EXP is not equal to GOT, according to a comparison
 * callback in TYPE_INFO. If they are not equal, optionally use a
 * print callback in TYPE_INFO to print them. */
#define GREATEST_ASSERT_EQUAL_Tm(MSG, EXP, GOT, TYPE_INFO, UDATA)              \
  do {                                                                         \
    greatest_type_info *type_info = (TYPE_INFO);                               \
    int greatest_eq = 0;                                                       \
    greatest_info.assertions++;                                                \
    if (greatest_do_assert_equal_t(EXP, GOT, type_info, UDATA,                 \
                                   &greatest_eq) != GREATEST_ERR_SUCCESS ||    \
        !greatest_eq) {                                                        \
      if (type_info == NULL || type_info->equal == NULL) {                     \
        GREATEST_FAILm("type_info->equal callback missing!");                  \
      } else {                                                                 \
        GREATEST_FAILm(MSG);                                                   \
      }                                                                        \
    }                                                                          \
  } while (GREATEST_WHILE_0)

/** @brief Pass the current test with a message. */
#define GREATEST_PASSm(MSG)                                                    \
  return (greatest_info.msg = (MSG), GREATEST_TEST_RES_PASS)

/** @brief Fail the current test with a message. */
#define GREATEST_FAILm(MSG)                                                    \
  return (greatest_info.fail_file = __FILE__,                                  \
          greatest_info.fail_line = (unsigned int)__LINE__,                    \
          greatest_info.msg = (MSG),                                           \
          (GREATEST_ABORT_ON_FAIL() ? abort() : (void)0),                      \
          GREATEST_TEST_RES_FAIL)

/* Optional GREATEST_FAILm variant that longjmps. */
#if GREATEST_USE_LONGJMP
/** @brief Fail and longjmp without a message. */
#define GREATEST_FAIL_WITH_LONGJMP() GREATEST_FAIL_WITH_LONGJMPm(NULL)
/** @brief Fail and longjmp with a message. */
#define GREATEST_FAIL_WITH_LONGJMPm(MSG)                                       \
  (greatest_info.fail_file = __FILE__,                                         \
   greatest_info.fail_line = (unsigned int)__LINE__,                           \
   greatest_info.msg = (MSG),                                                  \
   longjmp(greatest_info.jump_dest, GREATEST_TEST_RES_FAIL))
#endif

/** @brief Skip the current test with a message. */
#define GREATEST_SKIPm(MSG)                                                    \
  return (greatest_info.msg = (MSG), GREATEST_TEST_RES_SKIP)

/** @brief Check the result of a subfunction using ASSERT, etc. */
#define GREATEST_CHECK_CALL(RES)                                               \
  do {                                                                         \
    enum greatest_test_res greatest_RES = RES;                                 \
    if (greatest_RES != GREATEST_TEST_RES_PASS) {                              \
      return greatest_RES;                                                     \
    }                                                                          \
  } while (GREATEST_WHILE_0)

#if GREATEST_USE_TIME
/** @brief Macro GREATEST_SET_TIME. */
#define GREATEST_SET_TIME(NAME)                                                \
  NAME = clock();                                                              \
  if (NAME == (clock_t)-1) {                                                   \
    GREATEST_FPRINTF(GREATEST_STDOUT, "clock error: %s\n", #NAME);             \
    exit(EXIT_FAILURE);                                                        \
  }

/** @brief Macro GREATEST_CLOCK_DIFF. */
#define GREATEST_CLOCK_DIFF(C1, C2)                                            \
  GREATEST_FPRINTF(GREATEST_STDOUT, " (%lu ticks, %.3f sec)",                  \
                   (long unsigned int)(C2) - (long unsigned int)(C1),          \
                   (double)((C2) - (C1)) / (1.0 * (double)CLOCKS_PER_SEC))
#else
/** @brief Macro GREATEST_SET_TIME. */
#define GREATEST_SET_TIME(UNUSED)
/** @brief Macro GREATEST_CLOCK_DIFF. */
#define GREATEST_CLOCK_DIFF(UNUSED1, UNUSED2)
#endif

#if GREATEST_USE_LONGJMP
/** @brief Macro GREATEST_SAVE_CONTEXT. */
#define GREATEST_SAVE_CONTEXT()                                                \
  /* setjmp returns 0 (GREATEST_TEST_RES_PASS) on first call *                 \
   * so the test runs, then RES_FAIL from FAIL_WITH_LONGJMP. */                \
  ((enum greatest_test_res)(setjmp(greatest_info.jump_dest)))
#else
/** @brief Macro GREATEST_SAVE_CONTEXT. */
#define GREATEST_SAVE_CONTEXT()                                                \
  /*a no-op, since setjmp/longjmp aren't being used */                         \
  GREATEST_TEST_RES_PASS
#endif

/** @brief Run every suite / test function run within BODY in pseudo-random
 * order, seeded by SEED. (The top 3 bits of the seed are ignored.)
 *
 * This should be called like:
 *     GREATEST_SHUFFLE_TESTS(seed, {
 *         GREATEST_RUN_TEST(some_test);
 *         GREATEST_RUN_TEST(some_other_test);
 *         GREATEST_RUN_TEST(yet_another_test);
 *     });
 *
 * Note that the body of the second argument will be evaluated
 * multiple times. */
#define GREATEST_SHUFFLE_SUITES(SD, BODY) GREATEST_SHUFFLE(0, SD, BODY)
/** @brief Macro GREATEST_SHUFFLE_TESTS. */
#define GREATEST_SHUFFLE_TESTS(SD, BODY) GREATEST_SHUFFLE(1, SD, BODY)
/** @brief Macro GREATEST_SHUFFLE. */
#define GREATEST_SHUFFLE(ID, SD, BODY)                                         \
  do {                                                                         \
    struct greatest_prng *prng = &greatest_info.prng[ID];                      \
    greatest_prng_init_first_pass(ID);                                         \
    do {                                                                       \
      prng->count = 0;                                                         \
      if (prng->initialized) {                                                 \
        greatest_prng_step(ID);                                                \
      }                                                                        \
      BODY;                                                                    \
      if (!prng->initialized) {                                                \
        int greatest_prng_success = 0;                                         \
        if (greatest_prng_init_second_pass(ID, SD, &greatest_prng_success) !=  \
                GREATEST_ERR_SUCCESS ||                                        \
            !greatest_prng_success) {                                          \
          break;                                                               \
        }                                                                      \
      } else if (prng->count_run == prng->count_ceil) {                        \
        break;                                                                 \
      }                                                                        \
    } while (!GREATEST_FAILURE_ABORT());                                       \
    prng->count_run = prng->random_order = prng->initialized = 0;              \
  } while (GREATEST_WHILE_0)

/** @brief Include several function definitions in the main test file. */
#define GREATEST_MAIN_DEFS()                                                   \
                                                                               \
  /* Is FILTER a subset of NAME? */                                            \
  static int greatest_name_match(const char *name, const char *filter,         \
                                 int res_if_none) {                            \
    size_t offset = 0;                                                         \
    size_t filter_len = filter ? strlen(filter) : 0;                           \
    if (filter_len == 0) {                                                     \
      return res_if_none;                                                      \
    } /* no filter */                                                          \
    if (greatest_info.exact_name_match && strlen(name) != filter_len) {        \
      return 0; /* ignore substring matches */                                 \
    }                                                                          \
    while (name[offset] != '\0') {                                             \
      if (name[offset] == filter[0]) {                                         \
        if (0 == strncmp(&name[offset], filter, filter_len)) {                 \
          return 1;                                                            \
        }                                                                      \
      }                                                                        \
      offset++;                                                                \
    }                                                                          \
                                                                               \
    return 0;                                                                  \
  }                                                                            \
                                                                               \
  static void greatest_buffer_test_name(const char *name) {                    \
    struct greatest_run_info *g = &greatest_info;                              \
    size_t len = strlen(name), size = sizeof(g->name_buf);                     \
    size_t suffix_len = 0;                                                     \
    memset(g->name_buf, 0x00, size);                                           \
    if (len >= size) {                                                         \
      len = size - 1;                                                          \
    }                                                                          \
    GREATEST_MEMCPY(g->name_buf, size, name, len);                             \
    if (g->name_suffix && (len + 1 < size)) {                                  \
      g->name_buf[len] = '_';                                                  \
      suffix_len = strlen(g->name_suffix);                                     \
      if (len + 1 + suffix_len >= size) {                                      \
        suffix_len = size - (len + 1) - 1;                                     \
      }                                                                        \
      GREATEST_MEMCPY(&g->name_buf[len + 1], size - (len + 1), g->name_suffix, \
                      suffix_len);                                             \
    }                                                                          \
  }                                                                            \
                                                                               \
  /* Before running a test, check the name filtering and                       \
   * test shuffling state, if applicable, and then call setup hooks. */        \
  enum greatest_err greatest_test_pre(const char *name, int *out_should_run) { \
    struct greatest_run_info *g = &greatest_info;                              \
    int match;                                                                 \
    *out_should_run = 0;                                                       \
    greatest_buffer_test_name(name);                                           \
    match = greatest_name_match(g->name_buf, g->test_filter, 1) &&             \
            !greatest_name_match(g->name_buf, g->test_exclude, 0);             \
    if (GREATEST_LIST_ONLY()) { /* just listing test names */                  \
      if (match) {                                                             \
        GREATEST_FPRINTF(GREATEST_STDOUT, "  %s\n", g->name_buf);              \
      }                                                                        \
      goto clear;                                                              \
    }                                                                          \
    if (match && (!GREATEST_FIRST_FAIL() || g->suite.failed == 0)) {           \
      struct greatest_prng *p = &g->prng[1];                                   \
      if (p->random_order) {                                                   \
        p->count++;                                                            \
        if (!p->initialized || ((p->count - 1) != p->state)) {                 \
          goto clear; /* don't run this test yet */                            \
        }                                                                      \
      }                                                                        \
      if (g->running_test) {                                                   \
        GREATEST_FPRINTF(stderr, "Error: Test run inside another test.\n");    \
        return GREATEST_ERR_SUCCESS;                                           \
      }                                                                        \
      GREATEST_SET_TIME(g->suite.pre_test);                                    \
      if (g->setup) {                                                          \
        g->setup(g->setup_udata);                                              \
      }                                                                        \
      p->count_run++;                                                          \
      g->running_test = 1;                                                     \
      *out_should_run = 1; /* test should be run */                            \
      return GREATEST_ERR_SUCCESS;                                             \
    } else {                                                                   \
      goto clear; /* skipped */                                                \
    }                                                                          \
  clear:                                                                       \
    g->name_suffix = NULL;                                                     \
    return GREATEST_ERR_SUCCESS;                                               \
  }                                                                            \
                                                                               \
  static void greatest_do_pass(void) {                                         \
    struct greatest_run_info *g = &greatest_info;                              \
    if (GREATEST_IS_VERBOSE()) {                                               \
      GREATEST_FPRINTF(GREATEST_STDOUT, "PASS %s: %s", g->name_buf,            \
                       g->msg ? g->msg : "");                                  \
    } else {                                                                   \
      GREATEST_FPRINTF(GREATEST_STDOUT, ".");                                  \
    }                                                                          \
    g->suite.passed++;                                                         \
  }                                                                            \
                                                                               \
  static void greatest_do_fail(void) {                                         \
    struct greatest_run_info *g = &greatest_info;                              \
    if (GREATEST_IS_VERBOSE()) {                                               \
      GREATEST_FPRINTF(GREATEST_STDOUT, "FAIL %s: %s (%s:%u)", g->name_buf,    \
                       g->msg ? g->msg : "", g->fail_file, g->fail_line);      \
    } else {                                                                   \
      GREATEST_FPRINTF(GREATEST_STDOUT, "F");                                  \
      g->col++; /* add linebreak if in line of '.'s */                         \
      if (g->col != 0) {                                                       \
        GREATEST_FPRINTF(GREATEST_STDOUT, "\n");                               \
        g->col = 0;                                                            \
      }                                                                        \
      GREATEST_FPRINTF(GREATEST_STDOUT, "FAIL %s: %s (%s:%u)\n", g->name_buf,  \
                       g->msg ? g->msg : "", g->fail_file, g->fail_line);      \
    }                                                                          \
    g->suite.failed++;                                                         \
  }                                                                            \
                                                                               \
  static void greatest_do_skip(void) {                                         \
    struct greatest_run_info *g = &greatest_info;                              \
    if (GREATEST_IS_VERBOSE()) {                                               \
      GREATEST_FPRINTF(GREATEST_STDOUT, "SKIP %s: %s", g->name_buf,            \
                       g->msg ? g->msg : "");                                  \
    } else {                                                                   \
      GREATEST_FPRINTF(GREATEST_STDOUT, "s");                                  \
    }                                                                          \
    g->suite.skipped++;                                                        \
  }                                                                            \
                                                                               \
  void greatest_test_post(int res) {                                           \
    GREATEST_SET_TIME(greatest_info.suite.post_test);                          \
    if (greatest_info.teardown) {                                              \
      void *udata = greatest_info.teardown_udata;                              \
      greatest_info.teardown(udata);                                           \
    }                                                                          \
                                                                               \
    greatest_info.running_test = 0;                                            \
    if (res <= GREATEST_TEST_RES_FAIL) {                                       \
      greatest_do_fail();                                                      \
    } else if (res >= GREATEST_TEST_RES_SKIP) {                                \
      greatest_do_skip();                                                      \
    } else if (res == GREATEST_TEST_RES_PASS) {                                \
      greatest_do_pass();                                                      \
    }                                                                          \
    greatest_info.name_suffix = NULL;                                          \
    greatest_info.suite.tests_run++;                                           \
    greatest_info.col++;                                                       \
    if (GREATEST_IS_VERBOSE()) {                                               \
      GREATEST_CLOCK_DIFF(greatest_info.suite.pre_test,                        \
                          greatest_info.suite.post_test);                      \
      GREATEST_FPRINTF(GREATEST_STDOUT, "\n");                                 \
    } else if (greatest_info.col % greatest_info.width == 0) {                 \
      GREATEST_FPRINTF(GREATEST_STDOUT, "\n");                                 \
      greatest_info.col = 0;                                                   \
    }                                                                          \
    fflush(GREATEST_STDOUT);                                                   \
  }                                                                            \
                                                                               \
  static void report_suite(void) {                                             \
    if (greatest_info.suite.tests_run > 0) {                                   \
      GREATEST_FPRINTF(GREATEST_STDOUT,                                        \
                       "\n%u test%s - %u passed, %u failed, %u skipped",       \
                       greatest_info.suite.tests_run,                          \
                       greatest_info.suite.tests_run == 1 ? "" : "s",          \
                       greatest_info.suite.passed, greatest_info.suite.failed, \
                       greatest_info.suite.skipped);                           \
      GREATEST_CLOCK_DIFF(greatest_info.suite.pre_suite,                       \
                          greatest_info.suite.post_suite);                     \
      GREATEST_FPRINTF(GREATEST_STDOUT, "\n");                                 \
    }                                                                          \
  }                                                                            \
                                                                               \
  static void update_counts_and_reset_suite(void) {                            \
    greatest_info.setup = NULL;                                                \
    greatest_info.setup_udata = NULL;                                          \
    greatest_info.teardown = NULL;                                             \
    greatest_info.teardown_udata = NULL;                                       \
    greatest_info.passed += greatest_info.suite.passed;                        \
    greatest_info.failed += greatest_info.suite.failed;                        \
    greatest_info.skipped += greatest_info.suite.skipped;                      \
    greatest_info.tests_run += greatest_info.suite.tests_run;                  \
    memset(&greatest_info.suite, 0, sizeof(greatest_info.suite));              \
    greatest_info.col = 0;                                                     \
  }                                                                            \
                                                                               \
  static enum greatest_err greatest_suite_pre(const char *suite_name,          \
                                              int *out_should_run) {           \
    struct greatest_prng *p = &greatest_info.prng[0];                          \
    *out_should_run = 0;                                                       \
    if (!greatest_name_match(suite_name, greatest_info.suite_filter, 1) ||     \
        (GREATEST_FAILURE_ABORT())) {                                          \
      return GREATEST_ERR_SUCCESS;                                             \
    }                                                                          \
    if (p->random_order) {                                                     \
      p->count++;                                                              \
      if (!p->initialized || ((p->count - 1) != p->state)) {                   \
        return GREATEST_ERR_SUCCESS; /* don't run this suite yet */            \
      }                                                                        \
    }                                                                          \
    p->count_run++;                                                            \
    update_counts_and_reset_suite();                                           \
    GREATEST_FPRINTF(GREATEST_STDOUT, "\n* Suite %s:\n", suite_name);          \
    GREATEST_SET_TIME(greatest_info.suite.pre_suite);                          \
    *out_should_run = 1;                                                       \
    return GREATEST_ERR_SUCCESS;                                               \
  }                                                                            \
                                                                               \
  static void greatest_suite_post(void) {                                      \
    GREATEST_SET_TIME(greatest_info.suite.post_suite);                         \
    report_suite();                                                            \
  }                                                                            \
                                                                               \
  static void greatest_run_suite(greatest_suite_cb *suite_cb,                  \
                                 const char *suite_name) {                     \
    int greatest_should_run = 0;                                               \
    if (greatest_suite_pre(suite_name, &greatest_should_run) ==                \
            GREATEST_ERR_SUCCESS &&                                            \
        greatest_should_run) {                                                 \
      suite_cb();                                                              \
      greatest_suite_post();                                                   \
    }                                                                          \
  }                                                                            \
                                                                               \
  enum greatest_err greatest_do_assert_equal_t(                                \
      const void *expd, const void *got, greatest_type_info *type_info,        \
      void *udata, int *out_eq) {                                              \
    int eq = 0;                                                                \
    *out_eq = 0;                                                               \
    if (type_info == NULL || type_info->equal == NULL) {                       \
      return GREATEST_ERR_SUCCESS;                                             \
    }                                                                          \
    eq = type_info->equal(expd, got, udata);                                   \
    if (!eq) {                                                                 \
      if (type_info->print != NULL) {                                          \
        GREATEST_FPRINTF(GREATEST_STDOUT, "\nExpected: ");                     \
        (void)type_info->print(expd, udata);                                   \
        GREATEST_FPRINTF(GREATEST_STDOUT, "\n     Got: ");                     \
        (void)type_info->print(got, udata);                                    \
        GREATEST_FPRINTF(GREATEST_STDOUT, "\n");                               \
      }                                                                        \
    }                                                                          \
    *out_eq = eq;                                                              \
    return GREATEST_ERR_SUCCESS;                                               \
  }                                                                            \
                                                                               \
  static void greatest_usage(const char *name) {                               \
    GREATEST_FPRINTF(                                                          \
        GREATEST_STDOUT,                                                       \
        "Usage: %s [-hlfavex] [-s SUITE] [-t TEST] [-x EXCLUDE]\n"             \
        "  -h, --help  print this Help\n"                                      \
        "  -l          List suites and tests, then exit (dry run)\n"           \
        "  -f          Stop runner after first failure\n"                      \
        "  -a          Abort on first failure (implies -f)\n"                  \
        "  -v          Verbose output\n"                                       \
        "  -s SUITE    only run suites containing substring SUITE\n"           \
        "  -t TEST     only run tests containing substring TEST\n"             \
        "  -e          only run exact name match for -s or -t\n"               \
        "  -x EXCLUDE  exclude tests containing substring EXCLUDE\n",          \
        name);                                                                 \
  }                                                                            \
                                                                               \
  static void greatest_parse_options(int argc, char **argv) {                  \
    int i = 0;                                                                 \
    for (i = 1; i < argc; i++) {                                               \
      if (argv[i][0] == '-') {                                                 \
        char f = argv[i][1];                                                   \
        if ((f == 's' || f == 't' || f == 'x') && argc <= i + 1) {             \
          greatest_usage(argv[0]);                                             \
          exit(EXIT_FAILURE);                                                  \
        }                                                                      \
        switch (f) {                                                           \
        case 's': /* suite name filter */                                      \
          greatest_set_suite_filter(argv[i + 1]);                              \
          i++;                                                                 \
          break;                                                               \
        case 't': /* test name filter */                                       \
          greatest_set_test_filter(argv[i + 1]);                               \
          i++;                                                                 \
          break;                                                               \
        case 'x': /* test name exclusion */                                    \
          greatest_set_test_exclude(argv[i + 1]);                              \
          i++;                                                                 \
          break;                                                               \
        case 'e': /* exact name match */                                       \
          greatest_set_exact_name_match();                                     \
          break;                                                               \
        case 'f': /* first fail flag */                                        \
          greatest_stop_at_first_fail();                                       \
          break;                                                               \
        case 'a': /* abort() on fail flag */                                   \
          greatest_abort_on_fail();                                            \
          break;                                                               \
        case 'l': /* list only (dry run) */                                    \
          greatest_list_only();                                                \
          break;                                                               \
        case 'v': /* first fail flag */                                        \
          greatest_info.verbosity++;                                           \
          break;                                                               \
        case 'h': /* help */                                                   \
          greatest_usage(argv[0]);                                             \
          exit(EXIT_SUCCESS);                                                  \
        default:                                                               \
        case '-':                                                              \
          if (0 == strncmp("--help", argv[i], 6)) {                            \
            greatest_usage(argv[0]);                                           \
            exit(EXIT_SUCCESS);                                                \
          } else if (0 == strcmp("--", argv[i])) {                             \
            return; /* ignore following arguments */                           \
          }                                                                    \
          GREATEST_FPRINTF(GREATEST_STDOUT, "Unknown argument '%s'\n",         \
                           argv[i]);                                           \
          greatest_usage(argv[0]);                                             \
          exit(EXIT_FAILURE);                                                  \
        }                                                                      \
      }                                                                        \
    }                                                                          \
  }                                                                            \
                                                                               \
  enum greatest_err greatest_all_passed(int *out_passed) {                     \
    *out_passed = (greatest_info.failed == 0);                                 \
    return GREATEST_ERR_SUCCESS;                                               \
  }                                                                            \
                                                                               \
  void greatest_set_test_filter(const char *filter) {                          \
    greatest_info.test_filter = filter;                                        \
  }                                                                            \
                                                                               \
  void greatest_set_test_exclude(const char *filter) {                         \
    greatest_info.test_exclude = filter;                                       \
  }                                                                            \
                                                                               \
  void greatest_set_suite_filter(const char *filter) {                         \
    greatest_info.suite_filter = filter;                                       \
  }                                                                            \
                                                                               \
  void greatest_set_exact_name_match(void) {                                   \
    greatest_info.exact_name_match = 1;                                        \
  }                                                                            \
                                                                               \
  void greatest_stop_at_first_fail(void) {                                     \
    greatest_set_flag(GREATEST_FLAG_FIRST_FAIL);                               \
  }                                                                            \
                                                                               \
  void greatest_abort_on_fail(void) {                                          \
    greatest_set_flag(GREATEST_FLAG_ABORT_ON_FAIL);                            \
  }                                                                            \
                                                                               \
  void greatest_list_only(void) {                                              \
    greatest_set_flag(GREATEST_FLAG_LIST_ONLY);                                \
  }                                                                            \
                                                                               \
  void greatest_get_report(struct greatest_report_t *report) {                 \
    if (report) {                                                              \
      report->passed = greatest_info.passed;                                   \
      report->failed = greatest_info.failed;                                   \
      report->skipped = greatest_info.skipped;                                 \
      report->assertions = greatest_info.assertions;                           \
    }                                                                          \
  }                                                                            \
                                                                               \
  enum greatest_err greatest_get_verbosity(unsigned int *out_verbosity) {      \
    *out_verbosity = greatest_info.verbosity;                                  \
    return GREATEST_ERR_SUCCESS;                                               \
  }                                                                            \
                                                                               \
  void greatest_set_verbosity(unsigned int verbosity) {                        \
    greatest_info.verbosity = (unsigned char)verbosity;                        \
  }                                                                            \
                                                                               \
  void greatest_set_flag(greatest_flag_t flag) {                               \
    greatest_info.flags = (unsigned char)(greatest_info.flags | flag);         \
  }                                                                            \
                                                                               \
  void greatest_set_test_suffix(const char *suffix) {                          \
    greatest_info.name_suffix = suffix;                                        \
  }                                                                            \
                                                                               \
  void GREATEST_SET_SETUP_CB(greatest_setup_cb *cb, void *udata) {             \
    greatest_info.setup = cb;                                                  \
    greatest_info.setup_udata = udata;                                         \
  }                                                                            \
                                                                               \
  void GREATEST_SET_TEARDOWN_CB(greatest_teardown_cb *cb, void *udata) {       \
    greatest_info.teardown = cb;                                               \
    greatest_info.teardown_udata = udata;                                      \
  }                                                                            \
                                                                               \
  static int greatest_string_equal_cb(const void *expd, const void *got,       \
                                      void *udata) {                           \
    size_t *size = (size_t *)udata;                                            \
    return (size != NULL                                                       \
                ? (0 == strncmp((const char *)expd, (const char *)got, *size)) \
                : (0 == strcmp((const char *)expd, (const char *)got)));       \
  }                                                                            \
                                                                               \
  static int greatest_string_printf_cb(const void *t, void *udata) {           \
    (void)udata; /* note: does not check \0 termination. */                    \
    return GREATEST_FPRINTF(GREATEST_STDOUT, "%s", (const char *)t);           \
  }                                                                            \
                                                                               \
  greatest_type_info greatest_type_info_string = {                             \
      greatest_string_equal_cb,                                                \
      greatest_string_printf_cb,                                               \
  };                                                                           \
                                                                               \
  static int greatest_memory_equal_cb(const void *expd, const void *got,       \
                                      void *udata) {                           \
    greatest_memory_cmp_env *env = (greatest_memory_cmp_env *)udata;           \
    return (0 == memcmp(expd, got, env->size));                                \
  }                                                                            \
                                                                               \
  /* Hexdump raw memory, with differences highlighted */                       \
  static int greatest_memory_printf_cb(const void *t, void *udata) {           \
    greatest_memory_cmp_env *env = (greatest_memory_cmp_env *)udata;           \
    const unsigned char *buf = (const unsigned char *)t;                       \
    unsigned char diff_mark = ' ';                                             \
    FILE *out = GREATEST_STDOUT;                                               \
    size_t i, line_i, line_len = 0;                                            \
    int len = 0; /* format hexdump with differences highlighted */             \
    for (i = 0; i < env->size; i += line_len) {                                \
      diff_mark = ' ';                                                         \
      line_len = env->size - i;                                                \
      if (line_len > 16) {                                                     \
        line_len = 16;                                                         \
      }                                                                        \
      for (line_i = i; line_i < i + line_len; line_i++) {                      \
        if (env->exp[line_i] != env->got[line_i])                              \
          diff_mark = 'X';                                                     \
      }                                                                        \
      len += GREATEST_FPRINTF(out, "\n%04x %c ", (unsigned int)i, diff_mark);  \
      for (line_i = i; line_i < i + line_len; line_i++) {                      \
        int m = env->exp[line_i] == env->got[line_i]; /* match? */             \
        len += GREATEST_FPRINTF(out, "%02x%c", buf[line_i], m ? ' ' : '<');    \
      }                                                                        \
      for (line_i = 0; line_i < 16 - line_len; line_i++) {                     \
        len += GREATEST_FPRINTF(out, "   ");                                   \
      }                                                                        \
      GREATEST_FPRINTF(out, " ");                                              \
      for (line_i = i; line_i < i + line_len; line_i++) {                      \
        unsigned char c = buf[line_i];                                         \
        len += GREATEST_FPRINTF(out, "%c", isprint(c) ? c : '.');              \
      }                                                                        \
    }                                                                          \
    len += GREATEST_FPRINTF(out, "\n");                                        \
    return len;                                                                \
  }                                                                            \
                                                                               \
  void greatest_prng_init_first_pass(int id) {                                 \
    greatest_info.prng[id].random_order = 1;                                   \
    greatest_info.prng[id].count_run = 0;                                      \
  }                                                                            \
                                                                               \
  enum greatest_err greatest_prng_init_second_pass(int id, unsigned long seed, \
                                                   int *out_success) {         \
    struct greatest_prng *p = &greatest_info.prng[id];                         \
    *out_success = 0;                                                          \
    if (p->count == 0) {                                                       \
      return GREATEST_ERR_SUCCESS;                                             \
    }                                                                          \
    p->count_ceil = p->count;                                                  \
    for (p->m = 1; p->m < p->count; p->m <<= 1) {                              \
    }                                                                          \
    p->state = seed & 0x1fffffffUL;   /* only use lower 29 bits */             \
    p->a = 4LU * p->state;            /* to avoid overflow when */             \
    p->a = (p->a ? p->a : 4UL) | 1UL; /* multiplied by 4 */                    \
    p->c = 2147483647UL;              /* and so p->c ((2 ** 31) - 1) is */     \
    p->initialized = 1;               /* always relatively prime to p->a. */   \
    GREATEST_FPRINTF(stderr, "init_second_pass: a %lu, c %lu, state %lu\n",    \
                     p->a, p->c, p->state);                                    \
    *out_success = 1;                                                          \
    return GREATEST_ERR_SUCCESS;                                               \
  }                                                                            \
                                                                               \
  /* Step the pseudorandom number generator until its state reaches            \
   * another test ID between 0 and the test count.                             \
   * This use a linear congruential pseudorandom number generator,             \
   * with the power-of-two ceiling of the test count as the modulus, the       \
   * masked seed as the multiplier, and a prime as the increment. For          \
   * each generated value < the test count, run the corresponding test.        \
   * This will visit all IDs 0 <= X < mod once before repeating,               \
   * with a starting position chosen based on the initial seed.                \
   * For details, see: Knuth, The Art of Computer Programming                  \
   * Volume. 2, section 3.2.1. */                                              \
  void greatest_prng_step(int id) {                                            \
    struct greatest_prng *p = &greatest_info.prng[id];                         \
    do {                                                                       \
      p->state = ((p->a * p->state) + p->c) & (p->m - 1);                      \
    } while (p->state >= p->count_ceil);                                       \
  }                                                                            \
                                                                               \
  void GREATEST_INIT(void) {                                                   \
    /* Suppress unused function warning if features aren't used */             \
    (void)&greatest_run_suite;                                                 \
    (void)&greatest_parse_options;                                             \
    (void)&greatest_prng_step;                                                 \
    (void)&greatest_prng_init_first_pass;                                      \
    (void)&greatest_prng_init_second_pass;                                     \
    (void)&greatest_set_test_suffix;                                           \
                                                                               \
    memset(&greatest_info, 0, sizeof(greatest_info));                          \
    greatest_info.width = GREATEST_DEFAULT_WIDTH;                              \
    GREATEST_SET_TIME(greatest_info.begin);                                    \
  }                                                                            \
                                                                               \
  /* Report passes, failures, skipped tests, the number of                     \
   * assertions, and the overall run time. */                                  \
  void GREATEST_PRINT_REPORT(void) {                                           \
    if (!GREATEST_LIST_ONLY()) {                                               \
      update_counts_and_reset_suite();                                         \
      GREATEST_SET_TIME(greatest_info.end);                                    \
      GREATEST_FPRINTF(GREATEST_STDOUT, "\nTotal: %u test%s",                  \
                       greatest_info.tests_run,                                \
                       greatest_info.tests_run == 1 ? "" : "s");               \
      GREATEST_CLOCK_DIFF(greatest_info.begin, greatest_info.end);             \
      GREATEST_FPRINTF(GREATEST_STDOUT, ", %u assertion%s\n",                  \
                       greatest_info.assertions,                               \
                       greatest_info.assertions == 1 ? "" : "s");              \
      GREATEST_FPRINTF(GREATEST_STDOUT, "Pass: %u, fail: %u, skip: %u.\n",     \
                       greatest_info.passed, greatest_info.failed,             \
                       greatest_info.skipped);                                 \
    }                                                                          \
  }                                                                            \
                                                                               \
  greatest_type_info greatest_type_info_memory = {                             \
      greatest_memory_equal_cb,                                                \
      greatest_memory_printf_cb,                                               \
  };                                                                           \
                                                                               \
  greatest_run_info greatest_info

#if defined(_MSC_VER) && _MSC_VER >= 1400 && defined(_DEBUG) && !defined(_DLL)
/** @brief Disable modal CRT assertion/error dialogs in debug static CRT builds.
 */
#define GREATEST_DISABLE_CRT_DIALOGS()                                         \
  do {                                                                         \
    _CrtSetReportMode(_CRT_ASSERT, 0);                                         \
    _CrtSetReportMode(_CRT_ERROR, 0);                                          \
    _CrtSetReportMode(_CRT_WARN, 0);                                           \
  } while (GREATEST_WHILE_0)
#else
/** @brief No-op CRT dialog macro when not using debug static MSVC CRT. */
#define GREATEST_DISABLE_CRT_DIALOGS()                                         \
  do {                                                                         \
  } while (GREATEST_WHILE_0)
#endif

/** @brief Handle command-line arguments, etc. */
#define GREATEST_MAIN_BEGIN()                                                  \
  do {                                                                         \
    GREATEST_DISABLE_CRT_DIALOGS();                                            \
    GREATEST_INIT();                                                           \
    greatest_parse_options(argc, argv);                                        \
  } while (GREATEST_WHILE_0)

/** @brief Report results, exit with exit status based on results. */
#define GREATEST_MAIN_END()                                                    \
  return (GREATEST_PRINT_REPORT(),                                             \
          ((greatest_all_passed(&greatest_info.all_passed) ==                  \
                GREATEST_ERR_SUCCESS &&                                        \
            greatest_info.all_passed)                                          \
               ? EXIT_SUCCESS                                                  \
               : EXIT_FAILURE))

/* Make abbreviations without the GREATEST_ prefix for the
 * most commonly used symbols. */
#if GREATEST_USE_ABBREVS
/** @brief Macro TEST. */
#define TEST GREATEST_TEST
/** @brief Macro SUITE. */
#define SUITE GREATEST_SUITE
/** @brief Macro SUITE_EXTERN. */
#define SUITE_EXTERN GREATEST_SUITE_EXTERN
/** @brief Macro RUN_TEST. */
#define RUN_TEST GREATEST_RUN_TEST
/** @brief Macro RUN_TEST1. */
#define RUN_TEST1 GREATEST_RUN_TEST1
/** @brief Macro RUN_SUITE. */
#define RUN_SUITE GREATEST_RUN_SUITE
/** @brief Macro IGNORE_TEST. */
#define IGNORE_TEST GREATEST_IGNORE_TEST
/** @brief Macro ASSERT. */
#define ASSERT GREATEST_ASSERT
/** @brief Macro ASSERTm. */
#define ASSERTm GREATEST_ASSERTm
/** @brief Macro ASSERT_FALSE. */
#define ASSERT_FALSE GREATEST_ASSERT_FALSE
/** @brief Macro ASSERT_EQ. */
#define ASSERT_EQ GREATEST_ASSERT_EQ
/** @brief Macro ASSERT_NEQ. */
#define ASSERT_NEQ GREATEST_ASSERT_NEQ
/** @brief Macro ASSERT_GT. */
#define ASSERT_GT GREATEST_ASSERT_GT
/** @brief Macro ASSERT_GTE. */
#define ASSERT_GTE GREATEST_ASSERT_GTE
/** @brief Macro ASSERT_LT. */
#define ASSERT_LT GREATEST_ASSERT_LT
/** @brief Macro ASSERT_LTE. */
#define ASSERT_LTE GREATEST_ASSERT_LTE
/** @brief Macro ASSERT_EQ_FMT. */
#define ASSERT_EQ_FMT GREATEST_ASSERT_EQ_FMT
/** @brief Macro ASSERT_IN_RANGE. */
#define ASSERT_IN_RANGE GREATEST_ASSERT_IN_RANGE
/** @brief Macro ASSERT_EQUAL_T. */
#define ASSERT_EQUAL_T GREATEST_ASSERT_EQUAL_T
/** @brief Macro ASSERT_STR_EQ. */
#define ASSERT_STR_EQ GREATEST_ASSERT_STR_EQ
/** @brief Macro ASSERT_STRN_EQ. */
#define ASSERT_STRN_EQ GREATEST_ASSERT_STRN_EQ
/** @brief Macro ASSERT_MEM_EQ. */
#define ASSERT_MEM_EQ GREATEST_ASSERT_MEM_EQ
/** @brief Macro ASSERT_ENUM_EQ. */
#define ASSERT_ENUM_EQ GREATEST_ASSERT_ENUM_EQ
/** @brief Macro ASSERT_FALSEm. */
#define ASSERT_FALSEm GREATEST_ASSERT_FALSEm
/** @brief Macro ASSERT_EQm. */
#define ASSERT_EQm GREATEST_ASSERT_EQm
/** @brief Macro ASSERT_NEQm. */
#define ASSERT_NEQm GREATEST_ASSERT_NEQm
/** @brief Macro ASSERT_GTm. */
#define ASSERT_GTm GREATEST_ASSERT_GTm
/** @brief Macro ASSERT_GTEm. */
#define ASSERT_GTEm GREATEST_ASSERT_GTEm
/** @brief Macro ASSERT_LTm. */
#define ASSERT_LTm GREATEST_ASSERT_LTm
/** @brief Macro ASSERT_LTEm. */
#define ASSERT_LTEm GREATEST_ASSERT_LTEm
/** @brief Macro ASSERT_EQ_FMTm. */
#define ASSERT_EQ_FMTm GREATEST_ASSERT_EQ_FMTm
/** @brief Macro ASSERT_IN_RANGEm. */
#define ASSERT_IN_RANGEm GREATEST_ASSERT_IN_RANGEm
/** @brief Macro ASSERT_EQUAL_Tm. */
#define ASSERT_EQUAL_Tm GREATEST_ASSERT_EQUAL_Tm
/** @brief Macro ASSERT_STR_EQm. */
#define ASSERT_STR_EQm GREATEST_ASSERT_STR_EQm
/** @brief Macro ASSERT_STRN_EQm. */
#define ASSERT_STRN_EQm GREATEST_ASSERT_STRN_EQm
/** @brief Macro ASSERT_MEM_EQm. */
#define ASSERT_MEM_EQm GREATEST_ASSERT_MEM_EQm
/** @brief Macro ASSERT_ENUM_EQm. */
#define ASSERT_ENUM_EQm GREATEST_ASSERT_ENUM_EQm
/** @brief Macro PASS. */
#define PASS GREATEST_PASS
/** @brief Macro FAIL. */
#define FAIL GREATEST_FAIL
/** @brief Macro SKIP. */
#define SKIP GREATEST_SKIP
/** @brief Macro PASSm. */
#define PASSm GREATEST_PASSm
/** @brief Macro FAILm. */
#define FAILm GREATEST_FAILm
/** @brief Macro SKIPm. */
#define SKIPm GREATEST_SKIPm
/** @brief Macro SET_SETUP. */
#define SET_SETUP GREATEST_SET_SETUP_CB
/** @brief Macro SET_TEARDOWN. */
#define SET_TEARDOWN GREATEST_SET_TEARDOWN_CB
/** @brief Macro CHECK_CALL. */
#define CHECK_CALL GREATEST_CHECK_CALL
/** @brief Macro SHUFFLE_TESTS. */
#define SHUFFLE_TESTS GREATEST_SHUFFLE_TESTS
/** @brief Macro SHUFFLE_SUITES. */
#define SHUFFLE_SUITES GREATEST_SHUFFLE_SUITES

#ifdef GREATEST_VA_ARGS
/** @brief Macro RUN_TESTp. */
#define RUN_TESTp GREATEST_RUN_TESTp
#endif

#if GREATEST_USE_LONGJMP
/** @brief Macro ASSERT_OR_LONGJMP. */
#define ASSERT_OR_LONGJMP GREATEST_ASSERT_OR_LONGJMP
/** @brief Macro ASSERT_OR_LONGJMPm. */
#define ASSERT_OR_LONGJMPm GREATEST_ASSERT_OR_LONGJMPm
/** @brief Macro FAIL_WITH_LONGJMP. */
#define FAIL_WITH_LONGJMP GREATEST_FAIL_WITH_LONGJMP
/** @brief Macro FAIL_WITH_LONGJMPm. */
#define FAIL_WITH_LONGJMPm GREATEST_FAIL_WITH_LONGJMPm
#endif

#endif /* USE_ABBREVS */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif
