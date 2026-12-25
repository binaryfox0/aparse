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

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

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
} float_error_case_t;

static bool float_result_matches(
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

TEST test_float_success_values(void)
{
    float float_value = 0.0f;
    double double_value = 0.0;

    ASSERT(float_result_matches(APARSE_TYPE_FLOAT, sizeof(float_value),
            &float_value, "0.125", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(0.125f, float_value);
    ASSERT(float_result_matches(APARSE_TYPE_FLOAT, sizeof(float_value),
            &float_value, "-12.5", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(-12.5f, float_value);
    ASSERT(float_result_matches(APARSE_TYPE_FLOAT, sizeof(float_value),
            &float_value, "0x1.8p+1", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(3.0f, float_value);
    ASSERT(float_result_matches(APARSE_TYPE_FLOAT, sizeof(float_value),
            &float_value, "inf", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT(isinf(float_value));
    ASSERT(float_result_matches(APARSE_TYPE_FLOAT, sizeof(float_value),
            &float_value, "nan", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT(isnan(float_value));

    ASSERT(float_result_matches(APARSE_TYPE_DOUBLE, sizeof(double_value),
            &double_value, "250.0", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(250.0, double_value);
    ASSERT(float_result_matches(APARSE_TYPE_DOUBLE, sizeof(double_value),
            &double_value, "-0x1.8p+1", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT_EQ(-3.0, double_value);
    ASSERT(float_result_matches(APARSE_TYPE_DOUBLE, sizeof(double_value),
            &double_value, "-inf", APARSE_ERR_OK, APARSE_UERR_OK));
    ASSERT(isinf(double_value) && signbit(double_value));
    PASS();
}

TEST test_float_invalid_values(void)
{
    static const char *const invalid_values[] = {
        "", " ", " 1", "1 ", "+", "-", ".", "1.2x", "--1", "0x1p"
    };
    float float_value = 0.0f;

    for(size_t i = 0; i < ARRAY_COUNT(invalid_values); ++i)
    {
        ASSERT(float_result_matches(APARSE_TYPE_FLOAT, sizeof(float_value),
                &float_value, invalid_values[i], APARSE_ERR_USER,
                APARSE_UERR_INVALID_VALUE));
    }
    PASS();
}

TEST test_float_overflow_and_underflow(void)
{
    static const float_error_case_t cases[] = {
        {APARSE_TYPE_FLOAT, sizeof(float), "3.5e38", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_DOUBLE, sizeof(double), "1.8e308", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_FLOAT, sizeof(float), "1e99999", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_DOUBLE, sizeof(double), "1e99999", APARSE_UERR_VALUE_OVERFLOW},
        {APARSE_TYPE_FLOAT, sizeof(float), "1e-50", APARSE_UERR_VALUE_UNDERFLOW},
        {APARSE_TYPE_DOUBLE, sizeof(double), "1e-400", APARSE_UERR_VALUE_UNDERFLOW},
        {APARSE_TYPE_FLOAT, sizeof(float), "-1e-99999", APARSE_UERR_VALUE_UNDERFLOW},
        {APARSE_TYPE_DOUBLE, sizeof(double), "1e-99999", APARSE_UERR_VALUE_UNDERFLOW}
    };
    float float_value = 0.0f;
    double double_value = 0.0;

    for(size_t i = 0; i < ARRAY_COUNT(cases); ++i)
    {
        void *destination = cases[i].type == APARSE_TYPE_FLOAT ?
            (void *)&float_value : (void *)&double_value;
        ASSERT(float_result_matches(cases[i].type, cases[i].size,
                destination, cases[i].value, APARSE_ERR_USER,
                cases[i].user_error));
    }
    PASS();
}

TEST test_float_invalid_arguments_and_specification(void)
{
    float value = 0.0f;
    aparse_result_t result = {0};
    aparse_argument_t arg = {0};

    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT,
            aparse__process_primitive(NULL, "1.0", NULL, 0, &result));
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT,
            aparse__process_primitive(&arg, NULL, NULL, 0, &result));
    ASSERT_EQ(APARSE_ERR_INVALID_DESTINATION,
            aparse__process_primitive(&arg, "1.0", NULL, 0, &result));

    arg.kind = APARSE_ARGUMENT_OPTION;
    arg.type = APARSE_TYPE_FLOAT;
    arg.action = APARSE_ACTION_STORE;
    arg.size = sizeof(value);
    ASSERT_EQ(APARSE_ERR_INVALID_DESTINATION,
            aparse__process_primitive(&arg, "1.0", NULL, 0, &result));

    arg.out_val = &value;
    arg.type = APARSE_TYPE_BOOL;
    ASSERT_EQ(APARSE_ERR_INVALID_TYPE,
            aparse__process_primitive(&arg, "1.0", NULL, 0, &result));

    arg.type = APARSE_TYPE_FLOAT;
    arg.size = sizeof(value) + 1;
    ASSERT_EQ(APARSE_ERR_INVALID_SIZE,
            aparse__process_primitive(&arg, "1.0", NULL, 0, &result));
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(test_float_success_values);
    RUN_TEST(test_float_invalid_values);
    RUN_TEST(test_float_overflow_and_underflow);
    RUN_TEST(test_float_invalid_arguments_and_specification);
    GREATEST_MAIN_END();
}
