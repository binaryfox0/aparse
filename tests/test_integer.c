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
#include <stddef.h>
#include <stdint.h>

#include <aparse/aparse.h>
#include "aparse_values.h"
#include "greatest.h"

#define ARRAY_COUNT(array_) (sizeof(array_) / sizeof((array_)[0]))

typedef struct
{
    aparse_argument_type_t type;
    size_t size;
    const char *value;
    aparse_user_error_t user_error;
} integer_error_case_t;

static bool integer_result_matches(
        const aparse_argument_type_t type,
        const size_t size,
        void *out_val,
        const char *value,
        const aparse_error_t expected_status,
        const aparse_user_error_t expected_user_error)
{
    aparse_argument_t arg = {0};
    aparse_result_t result = {0};
    aparse_error_t status = APARSE_ERR_OK;

    arg.kind = APARSE_ARGUMENT_OPTION;
    arg.type = type;
    arg.action = APARSE_ACTION_STORE;
    arg.out_val = out_val;
    arg.size = size;

    status = aparse__process_primitive(&arg, value, NULL, 0, &result);
    if(status != expected_status)
        return false;
    if(status == APARSE_ERR_USER)
    {
        return result.user_error == expected_user_error &&
            result.arg == &arg && result.value == value;
    }
    return true;
}

TEST test_integer_success_and_radices(void)
{
    int64_t signed_value = 0;
    uint64_t unsigned_value = 0;
    static const char *const radix_values[] = {
        "42", "+42", "052", "0x2a", "0X2A", "0b101010", "0B101010",
        "0o52", "0O52"
    };

    for(size_t i = 0; i < ARRAY_COUNT(radix_values); ++i)
    {
        ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed_value),
                &signed_value, radix_values[i], APARSE_ERR_OK, APARSE_UERR_OK));
        ASSERT_EQ(42, signed_value);
        ASSERT(integer_result_matches(APARSE_TYPE_UINT, sizeof(unsigned_value),
                &unsigned_value, radix_values[i], APARSE_ERR_OK, APARSE_UERR_OK));
        ASSERT_EQ(42, unsigned_value);
    }

    ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed_value),
            &signed_value, "-0", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(0, signed_value);
    PASS();
}

TEST test_integer_width_boundaries(void)
{
    int8_t signed8 = 0;
    int16_t signed16 = 0;
    int32_t signed32 = 0;
    int64_t signed64 = 0;
    uint8_t unsigned8 = 0;
    uint16_t unsigned16 = 0;
    uint32_t unsigned32 = 0;
    uint64_t unsigned64 = 0;

    ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed8), &signed8,
            "-128", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(INT8_MIN, signed8);
    ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed8), &signed8,
            "127", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(INT8_MAX, signed8);
    ASSERT(integer_result_matches(APARSE_TYPE_UINT, sizeof(unsigned8), &unsigned8,
            "255", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(UINT8_MAX, unsigned8);

    ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed16), &signed16,
            "-32768", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(INT16_MIN, signed16);
    ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed16), &signed16,
            "32767", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(INT16_MAX, signed16);
    ASSERT(integer_result_matches(APARSE_TYPE_UINT, sizeof(unsigned16), &unsigned16,
            "65535", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(UINT16_MAX, unsigned16);

    ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed32), &signed32,
            "-2147483648", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(INT32_MIN, signed32);
    ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed32), &signed32,
            "2147483647", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(INT32_MAX, signed32);
    ASSERT(integer_result_matches(APARSE_TYPE_UINT, sizeof(unsigned32), &unsigned32,
            "4294967295", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(UINT32_MAX, unsigned32);

    ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed64), &signed64,
            "-9223372036854775808", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(INT64_MIN, signed64);
    ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed64), &signed64,
            "9223372036854775807", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(INT64_MAX, signed64);
    ASSERT(integer_result_matches(APARSE_TYPE_UINT, sizeof(unsigned64), &unsigned64,
            "18446744073709551615", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(UINT64_MAX, unsigned64);
    PASS();
}

TEST test_integer_invalid_values(void)
{
    static const char *const invalid_values[] = {
        "", "+", "-", " 1", "1 ", "0x", "0b", "0o", "0x-5", "0x+5",
        "0b2", "0o8", "08", "12x", "--1", "0xG"
    };
    int64_t signed_value = 0;
    uint64_t unsigned_value = 0;

    for(size_t i = 0; i < ARRAY_COUNT(invalid_values); ++i)
    {
        ASSERT(integer_result_matches(APARSE_TYPE_INT, sizeof(signed_value),
                &signed_value, invalid_values[i], APARSE_ERR_USER,
                APARSE_UERR_INVALID_VALUE));
    }
    ASSERT(integer_result_matches(APARSE_TYPE_UINT, sizeof(unsigned_value),
            &unsigned_value, "-1", APARSE_ERR_USER, APARSE_UERR_INVALID_VALUE));
    PASS();
}

TEST test_integer_overflow_and_underflow(void)
{
    static const integer_error_case_t cases[] = {
        {APARSE_TYPE_INT, sizeof(int8_t), "128", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_INT, sizeof(int8_t), "-129", APARSE_UERR_VALUE_UNDERFLOW},
        {APARSE_TYPE_UINT, sizeof(uint8_t), "256", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_INT, sizeof(int16_t), "32768", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_INT, sizeof(int16_t), "-32769", APARSE_UERR_VALUE_UNDERFLOW},
        {APARSE_TYPE_UINT, sizeof(uint16_t), "65536", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_INT, sizeof(int32_t), "2147483648", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_INT, sizeof(int32_t), "-2147483649", APARSE_UERR_VALUE_UNDERFLOW},
        {APARSE_TYPE_UINT, sizeof(uint32_t), "4294967296", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_INT, sizeof(int64_t), "9223372036854775808", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_INT, sizeof(int64_t), "-9223372036854775809", APARSE_UERR_VALUE_UNDERFLOW},
        {APARSE_TYPE_UINT, sizeof(uint64_t), "18446744073709551616", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_INT, sizeof(int64_t), "18446744073709551616", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_INT, sizeof(int64_t), "-18446744073709551616", APARSE_UERR_VALUE_UNDERFLOW}
    };
    int64_t signed_value = 0;
    uint64_t unsigned_value = 0;

    for(size_t i = 0; i < ARRAY_COUNT(cases); ++i)
    {
        void *destination = cases[i].type == APARSE_TYPE_INT ?
            (void *)&signed_value : (void *)&unsigned_value;
        ASSERT(integer_result_matches(cases[i].type, cases[i].size,
                destination, cases[i].value, APARSE_ERR_USER,
                cases[i].user_error));
    }
    PASS();
}

TEST test_integer_invalid_arguments_and_specification(void)
{
    int value = 0;
    aparse_result_t result = {0};
    aparse_argument_t arg = {0};

    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT,
            aparse__process_primitive(NULL, "1", NULL, 0, &result));
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT,
            aparse__process_primitive(&arg, NULL, NULL, 0, &result));
    ASSERT_EQ(APARSE_ERR_INVALID_DESTINATION,
            aparse__process_primitive(&arg, "1", NULL, 0, &result));

    arg.kind = APARSE_ARGUMENT_OPTION;
    arg.type = APARSE_TYPE_INT;
    arg.action = APARSE_ACTION_STORE;
    arg.size = sizeof(value);
    ASSERT_EQ(APARSE_ERR_INVALID_DESTINATION,
            aparse__process_primitive(&arg, "1", NULL, 0, &result));

    arg.out_val = &value;
    arg.type = APARSE_TYPE_BOOL;
    ASSERT_EQ(APARSE_ERR_INVALID_TYPE,
            aparse__process_primitive(&arg, "1", NULL, 0, &result));

    arg.type = APARSE_TYPE_INT;
    arg.size = 3;
    ASSERT_EQ(APARSE_ERR_INVALID_SIZE,
            aparse__process_primitive(&arg, "1", NULL, 0, &result));
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();

    RUN_TEST(test_integer_success_and_radices);
    RUN_TEST(test_integer_width_boundaries);
    RUN_TEST(test_integer_invalid_values);
    RUN_TEST(test_integer_overflow_and_underflow);
    RUN_TEST(test_integer_invalid_arguments_and_specification);

    GREATEST_MAIN_END();
}
