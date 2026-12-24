
#include <aparse/aparse.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define APARSE__UTF16_HIGH_START       0xD800u
#define APARSE__UTF16_HIGH_END         0xDBFFu
#define APARSE__UTF16_LOW_START        0xDC00u
#define APARSE__UTF16_LOW_END          0xDFFFu
#define APARSE__UNICODE_REPLACEMENT    0xFFFDu

static bool aparse__is_valid_utf8(
        const uint8_t *source,
        const size_t length)
{
    uint8_t first;

    if(length == 0)
        return false;

    first = source[0];

    if(length == 1)
        return first <= 0x7F;

    if(length == 2)
        return first >= 0xC2 && first <= 0xDF
            && source[1] >= 0x80 && source[1] <= 0xBF;

    if(length == 3)
    {
        if(source[1] < 0x80 || source[1] > 0xBF
            || source[2] < 0x80 || source[2] > 0xBF)
            return false;

        if(first == 0xE0)
            return source[1] >= 0xA0;

        if(first == 0xED)
            return source[1] <= 0x9F;

        return first >= 0xE1 && first <= 0xEF;
    }

    if(length == 4)
    {
        if(source[2] < 0x80 || source[2] > 0xBF
            || source[3] < 0x80 || source[3] > 0xBF)
            return false;

        if(first == 0xF0)
            return source[1] >= 0x90 && source[1] <= 0xBF;

        if(first == 0xF4)
            return source[1] >= 0x80 && source[1] <= 0x8F;

        return first >= 0xF1 && first <= 0xF3
            && source[1] >= 0x80 && source[1] <= 0xBF;
    }

    return false;
}

static size_t aparse__utf8_sequence_length(
        const uint8_t first)
{
    if(first <= 0x7F)
        return 1;

    if(first >= 0xC2 && first <= 0xDF)
        return 2;

    if(first >= 0xE0 && first <= 0xEF)
        return 3;

    if(first >= 0xF0 && first <= 0xF4)
        return 4;

    return 0;
}

static size_t aparse__encode_utf8(
        const uint32_t codepoint,
        uint8_t output[4])
{
    if(codepoint <= 0x7F)
    {
        output[0] = (uint8_t)codepoint;
        return 1;
    }

    if(codepoint <= 0x7FF)
    {
        output[0] = (uint8_t)(0xC0u | (codepoint >> 6));
        output[1] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        return 2;
    }

    if(codepoint <= 0xFFFF)
    {
        output[0] = (uint8_t)(0xE0u | (codepoint >> 12));
        output[1] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        output[2] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        return 3;
    }

    output[0] = (uint8_t)(0xF0u | (codepoint >> 18));
    output[1] = (uint8_t)(0x80u | ((codepoint >> 12) & 0x3Fu));
    output[2] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
    output[3] = (uint8_t)(0x80u | (codepoint & 0x3Fu));

    return 4;
}

static aparse_error_t aparse__convert_utf16_to_utf8(
        const uint16_t *src,
        const size_t src_len,
        uint8_t *dest,
        size_t *dest_len,
        const aparse_conversion_mode_t mode)
{
    size_t input = 0;
    size_t output = 0;
    uint32_t codepoint = 0;
    uint8_t encoded[4] = {0};
    size_t encoded_len = 0;

    while(input < src_len)
    {
        codepoint = src[input++];

        if(codepoint >= APARSE__UTF16_HIGH_START
            && codepoint <= APARSE__UTF16_HIGH_END)
        {
            if(input < src_len
                && src[input] >= APARSE__UTF16_LOW_START
                && src[input] <= APARSE__UTF16_LOW_END)
            {
                codepoint = ((codepoint - APARSE__UTF16_HIGH_START) << 10)
                    + (src[input++] - APARSE__UTF16_LOW_START)
                    + 0x10000u;
            }
            else if(mode == APARSE_CONVERSION_STRICT)
            {
                return APARSE_ERR_INVALID_ENCODING;
            }
            else
            {
                codepoint = APARSE__UNICODE_REPLACEMENT;
            }
        }
        else if(codepoint >= APARSE__UTF16_LOW_START
            && codepoint <= APARSE__UTF16_LOW_END)
        {
            if(mode == APARSE_CONVERSION_STRICT)
                return APARSE_ERR_INVALID_ENCODING;

            codepoint = APARSE__UNICODE_REPLACEMENT;
        }

        encoded_len = aparse__encode_utf8(codepoint, encoded);

        if(output > SIZE_MAX - encoded_len)
            return APARSE_ERR_SIZE_OVERFLOW;

        if(dest != NULL)
        {
            for(size_t i = 0; i < encoded_len; ++i)
                dest[output + i] = encoded[i];
        }

        output += encoded_len;
    }

    *dest_len = output;
    return APARSE_ERR_OK;
}

static aparse_error_t aparse__convert_utf8_to_utf16(
        const uint8_t *src,
        const size_t src_len,
        uint16_t *dest,
        size_t *dest_len,
        const aparse_conversion_mode_t mode)
{
    size_t input = 0;
    size_t output = 0;
    size_t remaining = 0;
    size_t sequence_len = 0;
    size_t consumed = 0;
    uint32_t codepoint = 0;
    uint16_t encoded[2] = {0};
    size_t encoded_len = 0;
    uint8_t first = 0;
    bool valid = false;

    while(input < src_len)
    {
        remaining = src_len - input;
        first = src[input];
        sequence_len = aparse__utf8_sequence_length(first);
        consumed = 0;
        valid = false;
        codepoint = 0;

        if(sequence_len != 0 && sequence_len <= remaining)
            valid = aparse__is_valid_utf8(src + input, sequence_len);

        if(valid)
        {
            codepoint = (uint32_t)(first & (
                sequence_len == 1 ? 0x7Fu :
                sequence_len == 2 ? 0x1Fu :
                sequence_len == 3 ? 0x0Fu : 0x07u));

            for(size_t i = 1; i < sequence_len; ++i)
                codepoint = (codepoint << 6)
                    | (uint32_t)(src[input + i] & 0x3Fu);

            consumed = sequence_len;
        }
        else
        {
            if(mode == APARSE_CONVERSION_STRICT)
            {
                if(sequence_len != 0 && sequence_len > remaining)
                    return APARSE_ERR_INCOMPLETE_INPUT;

                return APARSE_ERR_INVALID_ENCODING;
            }

            codepoint = APARSE__UNICODE_REPLACEMENT;

            /* Replace an incomplete trailing sequence as one character.
             * Other malformed sequences replace one byte at a time. */
            if(sequence_len != 0 && sequence_len > remaining)
                consumed = remaining;
            else
                consumed = 1;
        }

        if(codepoint <= 0xFFFFu)
        {
            encoded[0] = (uint16_t)codepoint;
            encoded_len = 1;
        }
        else
        {
            codepoint -= 0x10000u;

            encoded[0] = (uint16_t)(
                APARSE__UTF16_HIGH_START + (codepoint >> 10));

            encoded[1] = (uint16_t)(
                APARSE__UTF16_LOW_START + (codepoint & 0x3FFu));

            encoded_len = 2;
        }

        if(output > SIZE_MAX - encoded_len)
            return APARSE_ERR_SIZE_OVERFLOW;

        if(dest != NULL)
        {
            for(size_t i = 0; i < encoded_len; ++i)
                dest[output + i] = encoded[i];
        }

        output += encoded_len;
        input += consumed;
    }

    *dest_len = output;
    return APARSE_ERR_OK;
}

aparse_error_t aparse_convert_utf16_to_utf8(
        const uint16_t *src,
        const size_t src_len,
        uint8_t *dest,
        const size_t dest_capacity,
        size_t *dest_len,
        const aparse_conversion_mode_t mode)
{
    aparse_error_t ret = APARSE_ERR_OK;
    size_t required = 0;

    if(dest_len == NULL
        || (src == NULL && src_len != 0)
        || (dest == NULL && dest_capacity != 0)
        || (mode != APARSE_CONVERSION_STRICT
            && mode != APARSE_CONVERSION_LENIENT))
        return APARSE_ERR_INVALID_ARGUMENT;

    *dest_len = 0;

    ret = aparse__convert_utf16_to_utf8(
        src, src_len, NULL, &required, mode);

    if(ret != APARSE_ERR_OK)
        return ret;

    if(dest == NULL)
    {
        *dest_len = required;
        return APARSE_ERR_OK;
    }

    if(dest_capacity < required)
    {
        *dest_len = required;
        return APARSE_ERR_BUFFER_TOO_SMALL;
    }

    ret = aparse__convert_utf16_to_utf8(
        src, src_len, dest, dest_len, mode);

    return ret;
}

aparse_error_t aparse_convert_utf8_to_utf16(
        const uint8_t *src,
        const size_t src_len,
        uint16_t *dest,
        const size_t dest_capacity,
        size_t *dest_len,
        const aparse_conversion_mode_t mode)
{
    aparse_error_t ret = APARSE_ERR_OK;
    size_t required = 0;

    if(dest_len == NULL
        || (src == NULL && src_len != 0)
        || (dest == NULL && dest_capacity != 0)
        || (mode != APARSE_CONVERSION_STRICT
            && mode != APARSE_CONVERSION_LENIENT))
        return APARSE_ERR_INVALID_ARGUMENT;

    *dest_len = 0;

    ret = aparse__convert_utf8_to_utf16(
        src, src_len, NULL, &required, mode);

    if(ret != APARSE_ERR_OK)
        return ret;

    if(dest == NULL)
    {
        *dest_len = required;
        return APARSE_ERR_OK;
    }

    if(dest_capacity < required)
    {
        *dest_len = required;
        return APARSE_ERR_BUFFER_TOO_SMALL;
    }

    ret = aparse__convert_utf8_to_utf16(
        src, src_len, dest, dest_len, mode);

    return ret;
}
