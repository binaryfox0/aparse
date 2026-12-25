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

TEST test_ez_option_macros(void)
{
    char string_value[16] = {0};
    int int_value = 0;
    uint32_t uint_value = 0;
    float float_value = 0.0f;
    double double_value = 0.0;
    bool enabled = false;
    bool disabled = true;
    int count = 0;
    uint32_t uint_count = 0;
    const aparse_argument_t args[] = {
        APARSE_EZ_OPTION(
            APARSE_TYPE_STRING, APARSE_ACTION_STORE, APARSE_NARGS_NONE,
            "-s", "--string", string_value, sizeof(string_value), "string"),
        APARSE_EZ_INT("-i", "--int", &int_value, "integer"),
        APARSE_EZ_UINT(NULL, "--uint", &uint_value, "unsigned integer"),
        APARSE_EZ_FLOAT(NULL, "--float", &float_value, "float"),
        APARSE_EZ_DOUBLE(NULL, "--double", &double_value, "double"),
        APARSE_EZ_FLAG("-e", "--enabled", &enabled, "enable"),
        APARSE_EZ_FLAG_FALSE(NULL, "--disabled", &disabled, "disable"),
        APARSE_EZ_COUNT(NULL, "--count", &count, "count"),
        APARSE_EZ_COUNT_UINT(NULL, "--uint-count", &uint_count, "unsigned count")
    };
    char *argv[] = {
        (char *)"test", "--string", "hello", "--int", "-12",
        "--uint", "42", "--float", "0.5", "--double", "2.25",
        "--enabled", "--disabled", "--count", "--count", "--uint-count"
    };
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(argv), argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, status);
    ASSERT_EQ(APARSE_UERR_OK, result.user_error);
    ASSERT_STR_EQ("hello", string_value);
    ASSERT_EQ(-12, int_value);
    ASSERT_EQ(42, uint_value);
    ASSERT_EQ(0.5f, float_value);
    ASSERT_EQ(2.25, double_value);
    ASSERT(enabled);
    ASSERT(!disabled);
    ASSERT_EQ(2, count);
    ASSERT_EQ(1, uint_count);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_ez_positional_macros(void)
{
    char *string_value = NULL;
    int int_value = 0;
    uint32_t uint_value = 0;
    float float_value = 0.0f;
    double double_value = 0.0;
    const aparse_argument_t args[] = {
        APARSE_EZ_POSITIONAL_STRING("STRING", &string_value, "string"),
        APARSE_EZ_POSITIONAL_INT("INT", &int_value, "integer"),
        APARSE_EZ_POSITIONAL_UINT("UINT", &uint_value, "unsigned integer"),
        APARSE_EZ_POSITIONAL_FLOAT("FLOAT", &float_value, "float"),
        APARSE_EZ_POSITIONAL_DOUBLE("DOUBLE", &double_value, "double")
    };
    char *argv[] = {
        (char *)"test", "value", "-7", "9", "1.5", "3.25"
    };
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(argv), argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, status);
    ASSERT_EQ(APARSE_UERR_OK, result.user_error);
    ASSERT(string_value == result.cmdline.tok[1]);
    ASSERT_EQ(-7, int_value);
    ASSERT_EQ(9, uint_value);
    ASSERT_EQ(1.5f, float_value);
    ASSERT_EQ(3.25, double_value);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_ez_invalid_numeric_value(void)
{
    int value = 0;
    const aparse_argument_t args[] = {
        APARSE_EZ_INT("-n", "--number", &value, "number")
    };
    char *argv[] = {(char *)"test", "--number", "not-a-number"};
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_argv(
            (int)ARRAY_COUNT(argv), argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_USER, status);
    ASSERT_EQ(APARSE_UERR_INVALID_VALUE, result.user_error);
    ASSERT_EQ(0, value);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_ez_composite_initializers(void)
{
    char *string_value = NULL;
    char positional_value[8] = {0};
    bool flag = false;
    int value = 0;
    const aparse_argument_t string_option =
        APARSE_EZ_STRING("-s", "--string", &string_value, "string");
    const aparse_argument_t positional = APARSE_EZ_POSITIONAL(
        APARSE_TYPE_STRING, APARSE_ACTION_STORE, APARSE_NARGS_NONE,
        "TEXT", positional_value, sizeof(positional_value), "text");
    const aparse_argument_t child_args[] = {
        APARSE_EZ_FLAG(NULL, "--flag", &flag, "flag")
    };
    const aparse_argument_t subcommands[] = {
        APARSE_EZ_SUBPARSER("run", "run command", child_args)
    };
    const aparse_argument_t extension_args[] = {
        APARSE_EZ_INT(NULL, "--value", &value, "value")
    };
    const aparse_argument_t wrappers[] = {
        APARSE_EZ_SUBPARSERS("COMMAND", subcommands),
        APARSE_EZ_EXTENSION(extension_args)
    };

    ASSERT_EQ(APARSE_ARGUMENT_OPTION, string_option.kind);
    ASSERT_EQ(APARSE_TYPE_STRING, string_option.type);
    ASSERT_EQ(APARSE_STRING_UNBOUNDED, string_option.size);
    ASSERT_EQ(APARSE_ARGUMENT_POSITIONAL, positional.kind);
    ASSERT_EQ(APARSE_TYPE_STRING, positional.type);
    ASSERT_EQ(sizeof(positional_value), positional.size);
    ASSERT_EQ(APARSE_ARGUMENT_SUBPARSER, subcommands[0].kind);
    ASSERT_EQ(ARRAY_COUNT(child_args), subcommands[0].children_count);
    ASSERT_EQ(APARSE_ARGUMENT_SUBPARSERS, wrappers[0].kind);
    ASSERT_EQ(ARRAY_COUNT(subcommands), wrappers[0].children_count);
    ASSERT_EQ(APARSE_ARGUMENT_EXTENSION, wrappers[1].kind);
    ASSERT_EQ(ARRAY_COUNT(extension_args), wrappers[1].children_count);
    PASS();
}

SUITE(test_ez_suite)
{
    RUN_TEST(test_ez_option_macros);
    RUN_TEST(test_ez_positional_macros);
    RUN_TEST(test_ez_invalid_numeric_value);
    RUN_TEST(test_ez_composite_initializers);
}