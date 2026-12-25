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

#include "aparse_internal.h"
#include "aparse_values.h"

#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

aparse_error_t aparse__value_error(
        aparse_result_t *result,
        const aparse_argument_t *arg,
        const char *value,
        const aparse_user_error_t error)
{
    result->user_error = error;
    result->arg = arg;
    result->value = value;
    return APARSE_ERR_USER;
}

#define APARSE__STORE_INTEGER(utype, stype, umax, smin, smax) \
    do { \
        if(is_unsigned) \
        { \
            if(num > (uint64_t)(umax)) \
                return aparse__value_error( \
                        result, arg, carg, \
                        APARSE_UERR_VALUE_OVERFLOW); \
            *(utype *)arg->out_val = (utype)num; \
        } \
        else \
        { \
            const uint64_t sign_bit = (uint64_t)(smax) + UINT64_C(1); \
            if(is_negative) \
            { \
                if(num > sign_bit) \
                    return aparse__value_error( \
                            result, arg, carg, \
                            APARSE_UERR_VALUE_UNDERFLOW); \
                *(stype *)arg->out_val = num == sign_bit ? \
                    (stype)(smin) : (stype)-(stype)num; \
            } \
            else \
            { \
                if(num > (uint64_t)(smax)) \
                    return aparse__value_error( \
                            result, arg, carg, \
                            APARSE_UERR_VALUE_OVERFLOW); \
                *(stype *)arg->out_val = (stype)num; \
            } \
        } \
        return APARSE_ERR_OK; \
    } while(0)

/*
 * Increment through the unsigned type so that wrap-around is well defined
 * (signed overflow would be undefined behaviour).
 */
#define APARSE__INCREMENT_INTEGER(utype) \
    do { ++*(utype *)arg->out_val; return APARSE_ERR_OK; } while(0)

aparse_error_t aparse__increment_integer(const aparse_argument_t *arg)
{
    if(!arg)
        return APARSE_ERR_INVALID_ARGUMENT;
    if(!arg->out_val)
        return APARSE_ERR_INVALID_DESTINATION;
    if(arg->type != APARSE_TYPE_INT && arg->type != APARSE_TYPE_UINT)
        return APARSE_ERR_INVALID_TYPE;

    switch(arg->size)
    {
        case sizeof(uint8_t):  APARSE__INCREMENT_INTEGER(uint8_t);
        case sizeof(uint16_t): APARSE__INCREMENT_INTEGER(uint16_t);
        case sizeof(uint32_t): APARSE__INCREMENT_INTEGER(uint32_t);
        case sizeof(uint64_t): APARSE__INCREMENT_INTEGER(uint64_t);
        default: return APARSE_ERR_INVALID_SIZE;
    }
}

static aparse_error_t aparse__process_integer(
        const aparse_argument_t *arg,
        const char *carg,
        aparse_result_t *result)
{
    const char *p = carg;
    char *endptr = NULL;
    bool is_unsigned = false;
    bool is_negative = false;
    int base = 10;
    unsigned long long parsed = 0;
    uint64_t num = 0;

    if(!arg || !carg || !result)
        return APARSE_ERR_INVALID_ARGUMENT;
    if(!arg->out_val)
        return APARSE_ERR_INVALID_DESTINATION;
    if(arg->type != APARSE_TYPE_INT && arg->type != APARSE_TYPE_UINT)
        return APARSE_ERR_INVALID_TYPE;
    if(arg->size != sizeof(uint8_t) && arg->size != sizeof(uint16_t) &&
       arg->size != sizeof(uint32_t) && arg->size != sizeof(uint64_t))
        return APARSE_ERR_INVALID_SIZE;

    is_unsigned = arg->type == APARSE_TYPE_UINT;
    if(*p == '-' || *p == '+')
    {
        is_negative = *p == '-';
        p++;
    }
    if(is_negative && is_unsigned)
        return aparse__value_error(result, arg, carg,
                APARSE_UERR_INVALID_VALUE);
    if(*p == '\0' || *p == '+' || *p == '-' || isspace((unsigned char)*p))
        return aparse__value_error(result, arg, carg,
                APARSE_UERR_INVALID_VALUE);

    if(p[0] == '0' && p[1] != '\0')
    {
        switch(tolower((unsigned char)p[1]))
        {
            case 'x': base = 16; p += 2; break;
            case 'b': base = 2;  p += 2; break;
            case 'o': base = 8;  p += 2; break;
            default:  base = 8;          break;
        }
    }

    /*
     * Re-validate after the base prefix: strtoull() itself accepts leading
     * whitespace and signs, so "0x-5" or "0x" must be rejected here.
     */
    if(!isalnum((unsigned char)*p))
        return aparse__value_error(result, arg, carg,
                APARSE_UERR_INVALID_VALUE);

    errno = 0;
    parsed = strtoull(p, &endptr, base);
    if(endptr == p || *endptr != '\0')
        return aparse__value_error(result, arg, carg,
                APARSE_UERR_INVALID_VALUE);
    if(errno == ERANGE || parsed > (unsigned long long)UINT64_MAX)
        return aparse__value_error(result, arg, carg, is_negative ?
                APARSE_UERR_VALUE_UNDERFLOW : APARSE_UERR_VALUE_OVERFLOW);

    num = (uint64_t)parsed;
    switch(arg->size)
    {
        case sizeof(uint8_t):
            APARSE__STORE_INTEGER(uint8_t, int8_t,
                    UINT8_MAX, INT8_MIN, INT8_MAX);
        case sizeof(uint16_t):
            APARSE__STORE_INTEGER(uint16_t, int16_t,
                    UINT16_MAX, INT16_MIN, INT16_MAX);
        case sizeof(uint32_t):
            APARSE__STORE_INTEGER(uint32_t, int32_t,
                    UINT32_MAX, INT32_MIN, INT32_MAX);
        case sizeof(uint64_t):
            APARSE__STORE_INTEGER(uint64_t, int64_t,
                    UINT64_MAX, INT64_MIN, INT64_MAX);
        default:
            return APARSE_ERR_INVALID_SIZE;
    }
}

#undef APARSE__STORE_INTEGER
#undef APARSE__INCREMENT_INTEGER

static aparse_error_t aparse__process_float(
        const aparse_argument_t *arg,
        const char *carg,
        aparse_result_t *result)
{
    char *endptr = NULL;
    long double value = 0.0L;
    long double max_value = 0.0L;

    if(!arg || !carg || !result)
        return APARSE_ERR_INVALID_ARGUMENT;
    if(!arg->out_val)
        return APARSE_ERR_INVALID_DESTINATION;
    if(arg->type != APARSE_TYPE_FLOAT && arg->type != APARSE_TYPE_DOUBLE)
        return APARSE_ERR_INVALID_TYPE;
    if((arg->type == APARSE_TYPE_FLOAT && arg->size != sizeof(float)) ||
       (arg->type == APARSE_TYPE_DOUBLE && arg->size != sizeof(double)))
        return APARSE_ERR_INVALID_SIZE;
    if(*carg == '\0' || isspace((unsigned char)*carg))
        return aparse__value_error(result, arg, carg,
                APARSE_UERR_INVALID_VALUE);

    errno = 0;
    value = strtold(carg, &endptr);
    if(endptr == carg || *endptr != '\0')
        return aparse__value_error(result, arg, carg,
                APARSE_UERR_INVALID_VALUE);
    if(errno == ERANGE)
    {
        if(isinf(value))
            return aparse__value_error(result, arg, carg,
                    APARSE_UERR_VALUE_OVERFLOW);
        if(value == 0.0L)
            return aparse__value_error(result, arg, carg,
                    APARSE_UERR_VALUE_UNDERFLOW);
    }

    max_value = arg->type == APARSE_TYPE_FLOAT ?
        (long double)FLT_MAX : (long double)DBL_MAX;
    if(isfinite(value) && fabsl(value) > max_value)
        return aparse__value_error(result, arg, carg,
                APARSE_UERR_VALUE_OVERFLOW);

    if(arg->type == APARSE_TYPE_FLOAT)
    {
        float converted = (float)value;
        if(value != 0.0L && converted == 0.0f)
            return aparse__value_error(result, arg, carg,
                    APARSE_UERR_VALUE_UNDERFLOW);
        *(float *)arg->out_val = converted;
    }
    else
    {
        double converted = (double)value;
        if(value != 0.0L && converted == 0.0)
            return aparse__value_error(result, arg, carg,
                    APARSE_UERR_VALUE_UNDERFLOW);
        *(double *)arg->out_val = converted;
    }

    return APARSE_ERR_OK;
}

aparse_error_t aparse__process_primitive(
        const aparse_argument_t *arg,
        const char *carg,
        const aparse__persistent_state_t *persistent,
        const size_t token_idx,
        aparse_result_t *result)
{
    aparse_error_t rc = APARSE_ERR_OK;

    /* Reject invalid caller input before the internal precondition assertions. */
    if(!arg || !carg || !result)
        return APARSE_ERR_INVALID_ARGUMENT;

    assert(arg);
    assert(carg);
    assert(result);
    if(!arg->out_val)
        return APARSE_ERR_INVALID_DESTINATION;

    switch(arg->type)
    {
        case APARSE_TYPE_STRING:
        {
            size_t len = 0;
            if(arg->size == APARSE_STRING_UNBOUNDED)
            {
                *(const char **)arg->out_val = carg;
                break;
            }

            /* The buffer must hold the string plus its terminating NUL. */
            len = strlen(carg);
            if(len >= arg->size)
            {
                rc = aparse__value_error(result, arg, carg,
                        APARSE_UERR_VALUE_OVERFLOW);
                break;
            }
            memcpy(arg->out_val, carg, len + 1);
            break;
        }

        case APARSE_TYPE_UTF16_STRING:
        {
            const char *token = NULL;
            size_t prefix_bytes = 0;
            size_t prefix_units = 0;
            size_t value_len = 0;

            if(!persistent || !persistent->argv ||
                    !persistent->utf16_argv || token_idx >= persistent->argc)
                return APARSE_ERR_INTERNAL;

            token = persistent->argv[token_idx];
            if((uintptr_t)carg < (uintptr_t)token ||
                    (uintptr_t)carg > (uintptr_t)(token + strlen(token)))
                return APARSE_ERR_INTERNAL;

            prefix_bytes = (size_t)(carg - token);
            value_len = strlen(carg);
            rc = aparse_convert_utf8_to_utf16(
                    (const uint8_t *)token, prefix_bytes, NULL, 0,
                    &prefix_units, APARSE_CONVERSION_STRICT);
            if(rc != APARSE_ERR_OK)
                break;

            if(arg->size == APARSE_STRING_UNBOUNDED)
            {
                *(const uint16_t **)arg->out_val =
                    persistent->utf16_argv[token_idx] + prefix_units;
                break;
            }

            {
                size_t required = 0;
                rc = aparse_convert_utf8_to_utf16(
                        (const uint8_t *)carg, value_len,
                        (uint16_t *)arg->out_val, arg->size - 1,
                        &required, APARSE_CONVERSION_STRICT);
                if(rc == APARSE_ERR_BUFFER_TOO_SMALL)
                    rc = aparse__value_error(result, arg, carg,
                            APARSE_UERR_VALUE_OVERFLOW);
                else if(rc == APARSE_ERR_OK)
                    ((uint16_t *)arg->out_val)[required] = 0;
            }
            break;
        }

        case APARSE_TYPE_INT:
        case APARSE_TYPE_UINT:
            rc = aparse__process_integer(arg, carg, result);
            break;

        case APARSE_TYPE_FLOAT:
        case APARSE_TYPE_DOUBLE:
            rc = aparse__process_float(arg, carg, result);
            break;

        default:
            return APARSE_ERR_INVALID_TYPE;
    }

    if(rc == APARSE_ERR_OK && arg->verify_fn)
    {
        char errmsg[APARSE_ERROR_MESSAGE_SIZE] = {0};
        if(!arg->verify_fn(arg, arg->out_val, 
                    errmsg, sizeof(errmsg), 
                    arg->userdata))
        {
            strcpy(result->verification_error, errmsg);
            return aparse__value_error(result, arg, carg,
                    APARSE_UERR_VERIFICATION);
        }
    }

    return rc;
}
