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

#include <aparse/aparse.h>
#include "greatest.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct
{
    const uint8_t *src;
    size_t src_len;
    aparse_error_t expected_error;
} utf8_error_case_t;

typedef struct
{
    const uint8_t *src;
    size_t src_len;
    const uint16_t *expected;
    size_t expected_len;
} utf8_lenient_case_t;

typedef struct
{
    const uint16_t *src;
    size_t src_len;
} utf16_error_case_t;

typedef struct
{
    const uint16_t *src;
    size_t src_len;
    const uint8_t *expected;
    size_t expected_len;
} utf16_lenient_case_t;

/* UTF-8 scalar-value boundaries, including embedded NUL and noncharacters. */
static const uint8_t utf8_boundaries[] =
{
    0x00,
    0x7F,
    0xC2, 0x80,
    0xDF, 0xBF,
    0xE0, 0xA0, 0x80,
    0xED, 0x9F, 0xBF,
    0xEE, 0x80, 0x80,
    0xEF, 0xB7, 0x90,
    0xEF, 0xBB, 0xBF,
    0xEF, 0xBF, 0xBE,
    0xEF, 0xBF, 0xBF,
    0xF0, 0x90, 0x80, 0x80,
    0xF4, 0x8F, 0xBF, 0xBF
};

static const uint16_t utf8_boundaries_expected[] =
{
    0x0000,
    0x007F,
    0x0080,
    0x07FF,
    0x0800,
    0xD7FF,
    0xE000,
    0xFDD0,
    0xFEFF,
    0xFFFE,
    0xFFFF,
    0xD800, 0xDC00,
    0xDBFF, 0xDFFF
};

/* Malformed UTF-8 sequences for strict-mode tests. */
static const uint8_t utf8_lone_continuation[] = { 0x80 };
static const uint8_t utf8_invalid_lead_c0[] = { 0xC0, 0x80 };
static const uint8_t utf8_invalid_lead_c1[] = { 0xC1, 0xBF };
static const uint8_t utf8_invalid_lead_f5[] = { 0xF5 };
static const uint8_t utf8_invalid_lead_ff[] = { 0xFF };
static const uint8_t utf8_bad_continuation[] = { 0xE2, 0x28, 0xA1 };
static const uint8_t utf8_overlong_3[] = { 0xE0, 0x80, 0x80 };
static const uint8_t utf8_encoded_surrogate[] = { 0xED, 0xA0, 0x80 };
static const uint8_t utf8_overlong_4[] = { 0xF0, 0x80, 0x80, 0x80 };
static const uint8_t utf8_above_max[] = { 0xF4, 0x90, 0x80, 0x80 };

static const uint8_t utf8_incomplete_2[] = { 0xC2 };
static const uint8_t utf8_incomplete_3[] = { 0xE2, 0x82 };
static const uint8_t utf8_incomplete_4[] = { 0xF0, 0x90, 0x80 };

static const utf8_error_case_t utf8_strict_cases[] =
{
    { utf8_lone_continuation, sizeof(utf8_lone_continuation), APARSE_ERR_INVALID_ENCODING },
    { utf8_invalid_lead_c0, sizeof(utf8_invalid_lead_c0), APARSE_ERR_INVALID_ENCODING },
    { utf8_invalid_lead_c1, sizeof(utf8_invalid_lead_c1), APARSE_ERR_INVALID_ENCODING },
    { utf8_invalid_lead_f5, sizeof(utf8_invalid_lead_f5), APARSE_ERR_INVALID_ENCODING },
    { utf8_invalid_lead_ff, sizeof(utf8_invalid_lead_ff), APARSE_ERR_INVALID_ENCODING },
    { utf8_bad_continuation, sizeof(utf8_bad_continuation), APARSE_ERR_INVALID_ENCODING },
    { utf8_overlong_3, sizeof(utf8_overlong_3), APARSE_ERR_INVALID_ENCODING },
    { utf8_encoded_surrogate, sizeof(utf8_encoded_surrogate), APARSE_ERR_INVALID_ENCODING },
    { utf8_overlong_4, sizeof(utf8_overlong_4), APARSE_ERR_INVALID_ENCODING },
    { utf8_above_max, sizeof(utf8_above_max), APARSE_ERR_INVALID_ENCODING },
    { utf8_incomplete_2, sizeof(utf8_incomplete_2), APARSE_ERR_INCOMPLETE_INPUT },
    { utf8_incomplete_3, sizeof(utf8_incomplete_3), APARSE_ERR_INCOMPLETE_INPUT },
    { utf8_incomplete_4, sizeof(utf8_incomplete_4), APARSE_ERR_INCOMPLETE_INPUT }
};

/* Expected UTF-16 output for lenient UTF-8 recovery cases. */
static const uint16_t utf8_replacement[] = { 0xFFFD };
static const uint16_t utf8_two_replacements[] = { 0xFFFD, 0xFFFD };
static const uint16_t utf8_three_replacements[] = { 0xFFFD, 0xFFFD, 0xFFFD };
static const uint16_t utf8_four_replacements[] =
{
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD
};
static const uint16_t utf8_bad_continuation_expected[] =
{
    0xFFFD, 0x0028, 0xFFFD
};

static const utf8_lenient_case_t utf8_lenient_cases[] =
{
    { utf8_lone_continuation, sizeof(utf8_lone_continuation), utf8_replacement, 1 },
    { utf8_invalid_lead_c0, sizeof(utf8_invalid_lead_c0), utf8_two_replacements, 2 },
    { utf8_invalid_lead_c1, sizeof(utf8_invalid_lead_c1), utf8_two_replacements, 2 },
    { utf8_invalid_lead_f5, sizeof(utf8_invalid_lead_f5), utf8_replacement, 1 },
    { utf8_invalid_lead_ff, sizeof(utf8_invalid_lead_ff), utf8_replacement, 1 },
    { utf8_bad_continuation, sizeof(utf8_bad_continuation), utf8_bad_continuation_expected, 3 },
    { utf8_overlong_3, sizeof(utf8_overlong_3), utf8_three_replacements, 3 },
    { utf8_encoded_surrogate, sizeof(utf8_encoded_surrogate), utf8_three_replacements, 3 },
    { utf8_overlong_4, sizeof(utf8_overlong_4), utf8_four_replacements, 4 },
    { utf8_above_max, sizeof(utf8_above_max), utf8_four_replacements, 4 },
    { utf8_incomplete_2, sizeof(utf8_incomplete_2), utf8_replacement, 1 },
    { utf8_incomplete_3, sizeof(utf8_incomplete_3), utf8_replacement, 1 },
    { utf8_incomplete_4, sizeof(utf8_incomplete_4), utf8_replacement, 1 }
};

/* UTF-16 scalar-value boundaries, including embedded NUL and noncharacters. */
static const uint16_t utf16_boundaries[] =
{
    0x0000,
    0x007F,
    0x0080,
    0x07FF,
    0x0800,
    0xD7FF,
    0xE000,
    0xFDD0,
    0xFEFF,
    0xFFFE,
    0xFFFF,
    0xD800, 0xDC00,
    0xDBFF, 0xDFFF
};

static const uint8_t utf16_boundaries_expected[] =
{
    0x00,
    0x7F,
    0xC2, 0x80,
    0xDF, 0xBF,
    0xE0, 0xA0, 0x80,
    0xED, 0x9F, 0xBF,
    0xEE, 0x80, 0x80,
    0xEF, 0xB7, 0x90,
    0xEF, 0xBB, 0xBF,
    0xEF, 0xBF, 0xBE,
    0xEF, 0xBF, 0xBF,
    0xF0, 0x90, 0x80, 0x80,
    0xF4, 0x8F, 0xBF, 0xBF
};

/* Malformed UTF-16 sequences for strict-mode tests. */
static const uint16_t utf16_lone_high[] = { 0xD800 };
static const uint16_t utf16_lone_low[] = { 0xDC00 };
static const uint16_t utf16_low_high[] = { 0xDC00, 0xD800 };
static const uint16_t utf16_high_bmp[] = { 0xD800, 0x0041 };
static const uint16_t utf16_trailing_high[] = { 0x0041, 0xD800 };
static const uint16_t utf16_two_highs[] = { 0xD800, 0xD800 };
static const uint16_t utf16_high_high_low[] = { 0xD800, 0xD800, 0xDC00 };

static const utf16_error_case_t utf16_strict_cases[] =
{
    { utf16_lone_high, sizeof(utf16_lone_high) / sizeof(uint16_t) },
    { utf16_lone_low, sizeof(utf16_lone_low) / sizeof(uint16_t) },
    { utf16_low_high, sizeof(utf16_low_high) / sizeof(uint16_t) },
    { utf16_high_bmp, sizeof(utf16_high_bmp) / sizeof(uint16_t) },
    { utf16_trailing_high, sizeof(utf16_trailing_high) / sizeof(uint16_t) },
    { utf16_two_highs, sizeof(utf16_two_highs) / sizeof(uint16_t) },
    { utf16_high_high_low, sizeof(utf16_high_high_low) / sizeof(uint16_t) }
};

/* Expected UTF-8 output for lenient UTF-16 recovery cases. */
static const uint8_t utf16_replacement[] = { 0xEF, 0xBF, 0xBD };
static const uint8_t utf16_two_replacements[] =
{
    0xEF, 0xBF, 0xBD,
    0xEF, 0xBF, 0xBD
};
static const uint8_t utf16_replacement_then_a[] =
{
    0xEF, 0xBF, 0xBD, 0x41
};
static const uint8_t utf16_replacement_then_u10000[] =
{
    0xEF, 0xBF, 0xBD,
    0xF0, 0x90, 0x80, 0x80
};
static const uint8_t utf16_a_then_replacement[] =
{
    0x41, 0xEF, 0xBF, 0xBD
};

static const utf16_lenient_case_t utf16_lenient_cases[] =
{
    { utf16_lone_high, 1, utf16_replacement, sizeof(utf16_replacement) },
    { utf16_lone_low, 1, utf16_replacement, sizeof(utf16_replacement) },
    { utf16_low_high, 2, utf16_two_replacements, sizeof(utf16_two_replacements) },
    { utf16_high_bmp, 2, utf16_replacement_then_a, sizeof(utf16_replacement_then_a) },
    { utf16_trailing_high, 2, utf16_a_then_replacement, sizeof(utf16_a_then_replacement) },
    { utf16_two_highs, 2, utf16_two_replacements, sizeof(utf16_two_replacements) },
    { utf16_high_high_low, 3, utf16_replacement_then_u10000,
        sizeof(utf16_replacement_then_u10000) }
};

TEST test_utf8_to_utf16_boundaries(void)
{
    uint16_t dest[16];
    size_t dest_len;
    size_t i;
    aparse_error_t error;

    for(i = 0; i < sizeof(dest) / sizeof(dest[0]); i++)
    {
        dest[i] = 0xA5A5;
    }

    dest_len = 0;
    error = aparse_convert_utf8_to_utf16(
        utf8_boundaries,
        sizeof(utf8_boundaries),
        dest,
        sizeof(dest) / sizeof(dest[0]),
        &dest_len,
        APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(
        sizeof(utf8_boundaries_expected) / sizeof(utf8_boundaries_expected[0]),
        dest_len);
    ASSERT(memcmp(dest, utf8_boundaries_expected,
        sizeof(utf8_boundaries_expected)) == 0);
    ASSERT_EQ(0xA5A5, dest[dest_len]);

    PASS();
}

TEST test_utf8_to_utf16_size_and_capacity(void)
{
    static const uint8_t src[] = { 0x41, 0xF0, 0x9F, 0x98, 0x80, 0x42 };
    static const uint16_t expected[] = { 0x0041, 0xD83D, 0xDE00, 0x0042 };
    uint16_t dest[8];
    size_t dest_len;
    size_t i;
    aparse_error_t error;

    dest_len = 0;
    error = aparse_convert_utf8_to_utf16(
        src, sizeof(src), NULL, 0, &dest_len, APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(sizeof(expected) / sizeof(expected[0]), dest_len);

    for(i = 0; i < sizeof(dest) / sizeof(dest[0]); i++)
    {
        dest[i] = 0xA5A5;
    }

    dest_len = 0;
    error = aparse_convert_utf8_to_utf16(
        src, sizeof(src), dest, 4, &dest_len, APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(4, dest_len);
    ASSERT(memcmp(dest, expected, sizeof(expected)) == 0);
    ASSERT_EQ(0xA5A5, dest[4]);

    for(i = 0; i < sizeof(dest) / sizeof(dest[0]); i++)
    {
        dest[i] = 0xA5A5;
    }

    dest_len = 0;
    error = aparse_convert_utf8_to_utf16(
        src, sizeof(src), dest, 3, &dest_len, APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_BUFFER_TOO_SMALL, error);
    ASSERT_EQ(4, dest_len);

    for(i = 0; i < sizeof(dest) / sizeof(dest[0]); i++)
    {
        ASSERT_EQ(0xA5A5, dest[i]);
    }

    PASS();
}

TEST test_utf8_to_utf16_strict_malformed(void)
{
    uint16_t dest[8];
    size_t dest_len;
    size_t i;
    size_t j;
    aparse_error_t error;

    for(i = 0; i < sizeof(utf8_strict_cases) / sizeof(utf8_strict_cases[0]); i++)
    {
        for(j = 0; j < sizeof(dest) / sizeof(dest[0]); j++)
        {
            dest[j] = 0xA5A5;
        }

        dest_len = 0;
        error = aparse_convert_utf8_to_utf16(
            utf8_strict_cases[i].src,
            utf8_strict_cases[i].src_len,
            dest,
            sizeof(dest) / sizeof(dest[0]),
            &dest_len,
            APARSE_CONVERSION_STRICT);

        ASSERT_EQ(utf8_strict_cases[i].expected_error, error);

        for(j = 0; j < sizeof(dest) / sizeof(dest[0]); j++)
        {
            ASSERT_EQ(0xA5A5, dest[j]);
        }
    }

    PASS();
}

TEST test_utf8_to_utf16_lenient_malformed(void)
{
    uint16_t dest[16];
    size_t dest_len;
    size_t i;
    aparse_error_t error;

    for(i = 0; i < sizeof(utf8_lenient_cases) / sizeof(utf8_lenient_cases[0]); i++)
    {
        dest_len = 0;
        error = aparse_convert_utf8_to_utf16(
            utf8_lenient_cases[i].src,
            utf8_lenient_cases[i].src_len,
            NULL,
            0,
            &dest_len,
            APARSE_CONVERSION_LENIENT);

        ASSERT_EQ(APARSE_ERR_OK, error);
        ASSERT_EQ(utf8_lenient_cases[i].expected_len, dest_len);

        dest_len = 0;
        error = aparse_convert_utf8_to_utf16(
            utf8_lenient_cases[i].src,
            utf8_lenient_cases[i].src_len,
            dest,
            sizeof(dest) / sizeof(dest[0]),
            &dest_len,
            APARSE_CONVERSION_LENIENT);

        ASSERT_EQ(APARSE_ERR_OK, error);
        ASSERT_EQ(utf8_lenient_cases[i].expected_len, dest_len);
        ASSERT(memcmp(dest, utf8_lenient_cases[i].expected,
            dest_len * sizeof(uint16_t)) == 0);
    }

    PASS();
}

TEST test_utf8_to_utf16_empty_input(void)
{
    uint16_t dest[1];
    size_t dest_len;
    aparse_error_t error;

    dest[0] = 0xA5A5;

    dest_len = 99;
    error = aparse_convert_utf8_to_utf16(
        NULL, 0, NULL, 0, &dest_len, APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(0, dest_len);

    dest_len = 99;
    error = aparse_convert_utf8_to_utf16(
        NULL, 0, dest, 0, &dest_len, APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(0, dest_len);
    ASSERT_EQ(0xA5A5, dest[0]);

    PASS();
}

TEST test_utf8_to_utf16_invalid_arguments(void)
{
    static const uint8_t src[] = { 0x41 };
    uint16_t dest[4];
    size_t dest_len;
    aparse_error_t error;

    dest_len = 0;

    error = aparse_convert_utf8_to_utf16(
        NULL, 1, dest, 4, &dest_len, APARSE_CONVERSION_STRICT);
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT, error);

    error = aparse_convert_utf8_to_utf16(
        src, sizeof(src), NULL, 1, &dest_len, APARSE_CONVERSION_STRICT);
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT, error);

    error = aparse_convert_utf8_to_utf16(
        src, sizeof(src), dest, 4, NULL, APARSE_CONVERSION_STRICT);
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT, error);

    error = aparse_convert_utf8_to_utf16(
        src, sizeof(src), dest, 4, &dest_len, (aparse_conversion_mode_t) 99);
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT, error);

    PASS();
}

TEST test_utf16_to_utf8_boundaries(void)
{
    uint8_t dest[36];
    size_t dest_len;
    aparse_error_t error;

    memset(dest, 0xA5, sizeof(dest));

    dest_len = 0;
    error = aparse_convert_utf16_to_utf8(
        utf16_boundaries,
        sizeof(utf16_boundaries) / sizeof(utf16_boundaries[0]),
        dest,
        sizeof(dest),
        &dest_len,
        APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(sizeof(utf16_boundaries_expected), dest_len);
    ASSERT(memcmp(dest, utf16_boundaries_expected,
        sizeof(utf16_boundaries_expected)) == 0);
    ASSERT_EQ(0xA5, dest[dest_len]);

    PASS();
}

TEST test_utf16_to_utf8_size_and_capacity(void)
{
    static const uint16_t src[] = { 0x0041, 0xD83D, 0xDE00, 0x0042 };
    static const uint8_t expected[] = { 0x41, 0xF0, 0x9F, 0x98, 0x80, 0x42 };
    uint8_t dest[8];
    size_t dest_len;
    size_t i;
    aparse_error_t error;

    dest_len = 0;
    error = aparse_convert_utf16_to_utf8(
        src,
        sizeof(src) / sizeof(src[0]),
        NULL,
        0,
        &dest_len,
        APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(sizeof(expected), dest_len);

    memset(dest, 0xA5, sizeof(dest));

    dest_len = 0;
    error = aparse_convert_utf16_to_utf8(
        src,
        sizeof(src) / sizeof(src[0]),
        dest,
        sizeof(expected),
        &dest_len,
        APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(sizeof(expected), dest_len);
    ASSERT(memcmp(dest, expected, sizeof(expected)) == 0);
    ASSERT_EQ(0xA5, dest[dest_len]);

    memset(dest, 0xA5, sizeof(dest));

    dest_len = 0;
    error = aparse_convert_utf16_to_utf8(
        src,
        sizeof(src) / sizeof(src[0]),
        dest,
        sizeof(expected) - 1,
        &dest_len,
        APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_BUFFER_TOO_SMALL, error);
    ASSERT_EQ(sizeof(expected), dest_len);

    for(i = 0; i < sizeof(dest); i++)
    {
        ASSERT_EQ(0xA5, dest[i]);
    }

    PASS();
}

TEST test_utf16_to_utf8_strict_malformed(void)
{
    uint8_t dest[16];
    size_t dest_len;
    size_t i;
    size_t j;
    aparse_error_t error;

    for(i = 0; i < sizeof(utf16_strict_cases) / sizeof(utf16_strict_cases[0]); i++)
    {
        memset(dest, 0xA5, sizeof(dest));

        dest_len = 0;
        error = aparse_convert_utf16_to_utf8(
            utf16_strict_cases[i].src,
            utf16_strict_cases[i].src_len,
            dest,
            sizeof(dest),
            &dest_len,
            APARSE_CONVERSION_STRICT);

        ASSERT_EQ(APARSE_ERR_INVALID_ENCODING, error);

        for(j = 0; j < sizeof(dest); j++)
        {
            ASSERT_EQ(0xA5, dest[j]);
        }
    }

    PASS();
}

TEST test_utf16_to_utf8_lenient_malformed(void)
{
    uint8_t dest[16];
    size_t dest_len;
    size_t i;
    aparse_error_t error;

    for(i = 0; i < sizeof(utf16_lenient_cases) / sizeof(utf16_lenient_cases[0]); i++)
    {
        dest_len = 0;
        error = aparse_convert_utf16_to_utf8(
            utf16_lenient_cases[i].src,
            utf16_lenient_cases[i].src_len,
            NULL,
            0,
            &dest_len,
            APARSE_CONVERSION_LENIENT);

        ASSERT_EQ(APARSE_ERR_OK, error);
        ASSERT_EQ(utf16_lenient_cases[i].expected_len, dest_len);

        memset(dest, 0xA5, sizeof(dest));

        dest_len = 0;
        error = aparse_convert_utf16_to_utf8(
            utf16_lenient_cases[i].src,
            utf16_lenient_cases[i].src_len,
            dest,
            sizeof(dest),
            &dest_len,
            APARSE_CONVERSION_LENIENT);

        ASSERT_EQ(APARSE_ERR_OK, error);
        ASSERT_EQ(utf16_lenient_cases[i].expected_len, dest_len);
        ASSERT(memcmp(dest, utf16_lenient_cases[i].expected, dest_len) == 0);
    }

    PASS();
}

TEST test_utf16_to_utf8_empty_input(void)
{
    uint8_t dest[1];
    size_t dest_len;
    aparse_error_t error;

    dest[0] = 0xA5;

    dest_len = 99;
    error = aparse_convert_utf16_to_utf8(
        NULL, 0, NULL, 0, &dest_len, APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(0, dest_len);

    dest_len = 99;
    error = aparse_convert_utf16_to_utf8(
        NULL, 0, dest, 0, &dest_len, APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(0, dest_len);
    ASSERT_EQ(0xA5, dest[0]);

    PASS();
}

TEST test_utf16_to_utf8_invalid_arguments(void)
{
    static const uint16_t src[] = { 0x0041 };
    uint8_t dest[4];
    size_t dest_len;
    aparse_error_t error;

    dest_len = 0;

    error = aparse_convert_utf16_to_utf8(
        NULL, 1, dest, sizeof(dest), &dest_len, APARSE_CONVERSION_STRICT);
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT, error);

    error = aparse_convert_utf16_to_utf8(
        src, 1, NULL, 1, &dest_len, APARSE_CONVERSION_STRICT);
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT, error);

    error = aparse_convert_utf16_to_utf8(
        src, 1, dest, sizeof(dest), NULL, APARSE_CONVERSION_STRICT);
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT, error);

    error = aparse_convert_utf16_to_utf8(
        src, 1, dest, sizeof(dest), &dest_len, (aparse_conversion_mode_t) 99);
    ASSERT_EQ(APARSE_ERR_INVALID_ARGUMENT, error);

    PASS();
}

TEST test_utf8_utf16_round_trip(void)
{
    static const uint8_t src[] =
    {
        0x41,
        0xC2, 0xA2,
        0xE2, 0x82, 0xAC,
        0xF0, 0x9F, 0x98, 0x80,
        0xF4, 0x8F, 0xBF, 0xBF
    };
    uint16_t intermediate[16];
    uint8_t dest[sizeof(src)];
    size_t intermediate_len;
    size_t dest_len;
    aparse_error_t error;

    intermediate_len = 0;
    error = aparse_convert_utf8_to_utf16(
        src,
        sizeof(src),
        intermediate,
        sizeof(intermediate) / sizeof(intermediate[0]),
        &intermediate_len,
        APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);

    dest_len = 0;
    error = aparse_convert_utf16_to_utf8(
        intermediate,
        intermediate_len,
        dest,
        sizeof(dest),
        &dest_len,
        APARSE_CONVERSION_STRICT);

    ASSERT_EQ(APARSE_ERR_OK, error);
    ASSERT_EQ(sizeof(src), dest_len);
    ASSERT(memcmp(src, dest, sizeof(src)) == 0);

    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();

    RUN_TEST(test_utf8_to_utf16_boundaries);
    RUN_TEST(test_utf8_to_utf16_size_and_capacity);
    RUN_TEST(test_utf8_to_utf16_strict_malformed);
    RUN_TEST(test_utf8_to_utf16_lenient_malformed);
    RUN_TEST(test_utf8_to_utf16_empty_input);
    RUN_TEST(test_utf8_to_utf16_invalid_arguments);

    RUN_TEST(test_utf16_to_utf8_boundaries);
    RUN_TEST(test_utf16_to_utf8_size_and_capacity);
    RUN_TEST(test_utf16_to_utf8_strict_malformed);
    RUN_TEST(test_utf16_to_utf8_lenient_malformed);
    RUN_TEST(test_utf16_to_utf8_empty_input);
    RUN_TEST(test_utf16_to_utf8_invalid_arguments);

    RUN_TEST(test_utf8_utf16_round_trip);

    GREATEST_MAIN_END();
}
