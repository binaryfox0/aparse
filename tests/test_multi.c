/*
 * MIT License
 *
 * Copyright (c) 2026 binaryfox0
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <stdbool.h>
#include <stdint.h>

#include <aparse/aparse.h>
#include "greatest.h"

#define ARRAY_COUNT(array_) (sizeof(array_) / sizeof((array_)[0]))

static bool option_status_matches(
        const size_t nargs,
        const char *terminator,
        const aparse_action_t action,
        char *const *argv,
        const size_t argc,
        const aparse_error_t expected_status,
        const aparse_user_error_t expected_user_error,
        const size_t expected_size)
{
    aparse_array_t values = {0};
    bool verbose = false;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .action = action,
            .longopt = "--values",
            .out_val = &values,
            .size = APARSE_STRING_UNBOUNDED,
            .nargs = nargs,
            .terminator = terminator
        },
        APARSE_EZ_FLAG(NULL, "--verbose", &verbose, "verbose output")
    };
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_argv(
            (int)argc, argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);
    bool matches = status == expected_status;

    if(matches && status == APARSE_ERR_OK)
        matches = result.user_error == APARSE_UERR_OK &&
            values.size == expected_size;
    else if(matches && status == APARSE_ERR_USER)
        matches = result.user_error == expected_user_error &&
            (result.user_error == APARSE_UERR_UNEXPECTED_ARGUMENT ?
                result.unexpected_args[0] == result.cmdline.tok[2] : /* only if the option with nargs need 0 arg */
                result.arg == &args[0]);

    aparse_destroy_array(&values, &aparse_default_config);
    aparse_destroy_result(&result, &aparse_default_config);
    return matches;
}

TEST test_multi_argument_option(void)
{
    aparse_array_t values = {0};
    bool verbose = false;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .action = APARSE_ACTION_APPEND,
            .longopt = "--values",
            .out_val = &values,
            .size = APARSE_STRING_UNBOUNDED,
            .nargs = APARSE_NARGS(APARSE_NARGS_EXACT, 3)
        },
        APARSE_EZ_FLAG(NULL, "--verbose", &verbose, "verbose output")
    };
    char *argv[] = {
        (char *)"test", (char *)"--values=first", (char *)"second",
        (char *)"third", (char *)"--verbose"
    };
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(argv), argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);
    const char *const *items = values.data;

    ASSERT_EQ(APARSE_ERR_OK, status);
    ASSERT_EQ(APARSE_UERR_OK, result.user_error);
    ASSERT_EQ(3, values.size);
    ASSERT(items != NULL);
    ASSERT_STR_EQ("first", items[0]);
    ASSERT_STR_EQ("second", items[1]);
    ASSERT_STR_EQ("third", items[2]);
    ASSERT(verbose);

    aparse_destroy_array(&values, &aparse_default_config);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_multi_nargs_none(void)
{
    const char *value = NULL;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .action = APARSE_ACTION_STORE,
            .longopt = "--value",
            .out_val = &value,
            .size = APARSE_STRING_UNBOUNDED,
            .nargs = APARSE_NARGS_NONE
        }
    };
    char *value_argv[] = {(char *)"test", (char *)"--value", (char *)"one"};
    char *missing_argv[] = {(char *)"test", (char *)"--value"};
    aparse_result_t result = {0};
    aparse_error_t status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(value_argv), value_argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, status);
    ASSERT_STR_EQ("one", value);
    aparse_destroy_result(&result, &aparse_default_config);

    value = NULL;
    status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(missing_argv), missing_argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);
    ASSERT_EQ(APARSE_ERR_USER, status);
    ASSERT_EQ(APARSE_UERR_MISSING_VALUE, result.user_error);
    ASSERT_EQ(1, result.expected_count);
    ASSERT(result.arg == &args[0]);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_multi_nargs_minimum(void)
{
    aparse_array_t values = {0};
    bool verbose = false;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .action = APARSE_ACTION_APPEND,
            .longopt = "--values",
            .out_val = &values,
            .size = APARSE_STRING_UNBOUNDED,
            .nargs = APARSE_NARGS(APARSE_NARGS_MINIMUM, 2)
        },
        APARSE_EZ_FLAG(NULL, "--verbose", &verbose, "verbose output")
    };
    char *argv[] = {
        (char *)"test", (char *)"--values", (char *)"one", (char *)"two",
        (char *)"three", (char *)"--verbose"
    };
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(argv), argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);
    const char *const *items = values.data;

    ASSERT_EQ(APARSE_ERR_OK, status);
    ASSERT_EQ(3, values.size);
    ASSERT(items != NULL);
    ASSERT_STR_EQ("one", items[0]);
    ASSERT_STR_EQ("two", items[1]);
    ASSERT_STR_EQ("three", items[2]);
    ASSERT(verbose);

    aparse_destroy_array(&values, &aparse_default_config);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_multi_nargs_maximum(void)
{
    aparse_array_t values = {0};
    const char *tail = NULL;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .action = APARSE_ACTION_APPEND,
            .longopt = "--values",
            .out_val = &values,
            .size = APARSE_STRING_UNBOUNDED,
            .nargs = APARSE_NARGS(APARSE_NARGS_MAXIMUM, 2)
        },
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_STRING,
            .action = APARSE_ACTION_STORE,
            .metavar = "TAIL",
            .out_val = &tail,
            .size = APARSE_STRING_UNBOUNDED,
            .nargs = APARSE_NARGS_NONE
        }
    };
    char *argv[] = {
        (char *)"test", (char *)"--values", (char *)"one", (char *)"two",
        (char *)"tail"
    };
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(argv), argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);
    const char *const *items = values.data;

    ASSERT_EQ(APARSE_ERR_OK, status);
    ASSERT_EQ(2, values.size);
    ASSERT(items != NULL);
    ASSERT_STR_EQ("one", items[0]);
    ASSERT_STR_EQ("two", items[1]);
    ASSERT_STR_EQ("tail", tail);

    aparse_destroy_array(&values, &aparse_default_config);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_multi_nargs_until(void)
{
    aparse_array_t values = {0};
    bool verbose = false;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .action = APARSE_ACTION_APPEND,
            .longopt = "--values",
            .out_val = &values,
            .size = APARSE_STRING_UNBOUNDED,
            .nargs = APARSE_NARGS(APARSE_NARGS_UNTIL, 2),
            .terminator = "--end"
        },
        APARSE_EZ_FLAG(NULL, "--verbose", &verbose, "verbose output")
    };
    char *argv[] = {
        (char *)"test", (char *)"--values", (char *)"one",
        (char *)"--verbose", (char *)"two", (char *)"--end",
        (char *)"--verbose"
    };
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(argv), argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);
    const char *const *items = values.data;

    ASSERT_EQ(APARSE_ERR_OK, status);
    ASSERT_EQ(3, values.size);
    ASSERT(items != NULL);
    ASSERT_STR_EQ("one", items[0]);
    ASSERT_STR_EQ("--verbose", items[1]);
    ASSERT_STR_EQ("two", items[2]);
    ASSERT(verbose);

    aparse_destroy_array(&values, &aparse_default_config);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_multi_nargs_zero_counts_and_validation(void)
{
    char *empty_values[] = {
        (char *)"test", (char *)"--values", (char *)"--verbose"
    };
    char *until_values[] = {
        (char *)"test", (char *)"--values", (char *)"one", (char *)"two"
    };
    char *one_value[] = {
        (char *)"test", (char *)"--values", (char *)"one"
    };
    char *missing_terminator[] = {
        (char *)"test", (char *)"--values", (char *)"one", (char *)"--end"
    };
    const size_t invalid_mode =
        (size_t)APARSE_NARGS_COUNT << APARSE__NARGS_SHIFT;

    ASSERT(option_status_matches(
            APARSE_NARGS(APARSE_NARGS_MINIMUM, 0), NULL,
            APARSE_ACTION_APPEND, empty_values, ARRAY_COUNT(empty_values),
            APARSE_ERR_OK, APARSE_UERR_OK, 0));
    ASSERT(option_status_matches(
            APARSE_NARGS(APARSE_NARGS_MAXIMUM, 3), NULL,
            APARSE_ACTION_APPEND, empty_values, ARRAY_COUNT(empty_values),
            APARSE_ERR_OK, APARSE_UERR_OK, 0));
    ASSERT(option_status_matches(
            APARSE_NARGS(APARSE_NARGS_UNTIL, 0), NULL,
            APARSE_ACTION_APPEND, until_values, ARRAY_COUNT(until_values),
            APARSE_ERR_OK, APARSE_UERR_OK, 2));

    ASSERT(option_status_matches(
            APARSE_NARGS(APARSE_NARGS_EXACT, 0), NULL,
            APARSE_ACTION_APPEND, one_value, ARRAY_COUNT(one_value),
            APARSE_ERR_INVALID_SPEC, APARSE_UERR_OK, 0));
    ASSERT(option_status_matches(
            APARSE_NARGS(APARSE_NARGS_MAXIMUM, 0), NULL,
            APARSE_ACTION_APPEND, one_value, ARRAY_COUNT(one_value),
            APARSE_ERR_USER, APARSE_UERR_UNEXPECTED_ARGUMENT, 0));
    ASSERT(option_status_matches(
            invalid_mode, NULL, APARSE_ACTION_APPEND,
            one_value, ARRAY_COUNT(one_value), APARSE_ERR_INVALID_SPEC,
            APARSE_UERR_OK, 0));
    ASSERT(option_status_matches(
            APARSE_NARGS_NONE, NULL, (aparse_action_t)99,
            one_value, ARRAY_COUNT(one_value), APARSE_ERR_INVALID_SPEC,
            APARSE_UERR_OK, 0));

    ASSERT(option_status_matches(
            APARSE_NARGS(APARSE_NARGS_EXACT, 3), NULL,
            APARSE_ACTION_APPEND, one_value, ARRAY_COUNT(one_value),
            APARSE_ERR_USER, APARSE_UERR_MISSING_VALUE, 0));
    ASSERT(option_status_matches(
            APARSE_NARGS(APARSE_NARGS_MINIMUM, 2), NULL,
            APARSE_ACTION_APPEND, one_value, ARRAY_COUNT(one_value),
            APARSE_ERR_USER, APARSE_UERR_MISSING_VALUE, 0));
    ASSERT(option_status_matches(
            APARSE_NARGS(APARSE_NARGS_UNTIL, 2), "--end",
            APARSE_ACTION_APPEND, missing_terminator,
            ARRAY_COUNT(missing_terminator), APARSE_ERR_USER,
            APARSE_UERR_MISSING_VALUE, 0));
    PASS();
}

TEST test_multi_argument_positional(void)
{
    aparse_array_t values = {0};
    bool verbose = false;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_INT,
            .action = APARSE_ACTION_APPEND,
            .metavar = "VALUE",
            .out_val = &values,
            .size = sizeof(int32_t),
            .nargs = APARSE_NARGS(APARSE_NARGS_EXACT, 3)
        },
        APARSE_EZ_FLAG(NULL, "--verbose", &verbose, "verbose output")
    };
    char *argv[] = {
        (char *)"test", (char *)"10", (char *)"20", (char *)"30",
        (char *)"--verbose"
    };
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(argv), argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);
    const int32_t *items = values.data;

    ASSERT_EQ(APARSE_ERR_OK, status);
    ASSERT_EQ(APARSE_UERR_OK, result.user_error);
    ASSERT_EQ(3, values.size);
    ASSERT(items != NULL);
    ASSERT_EQ(10, items[0]);
    ASSERT_EQ(20, items[1]);
    ASSERT_EQ(30, items[2]);
    ASSERT(verbose);

    aparse_destroy_array(&values, &aparse_default_config);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

SUITE(test_multi_suite)
{
    RUN_TEST(test_multi_argument_option);
    RUN_TEST(test_multi_argument_positional);
    RUN_TEST(test_multi_nargs_none);
    RUN_TEST(test_multi_nargs_minimum);
    RUN_TEST(test_multi_nargs_maximum);
    RUN_TEST(test_multi_nargs_until);
    RUN_TEST(test_multi_nargs_zero_counts_and_validation);
}
