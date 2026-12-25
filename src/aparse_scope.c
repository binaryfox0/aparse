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

#include "aparse_scope.h"

#include <string.h>
#include "aparse_internal.h"
#include "aparse_argument.h"

aparse_error_t aparse__scope_create(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config,
        aparse__scope_t *out_scope)
{
    size_t args_total_count = 0;
    if(!out_scope || (!args && args_count > 0) ||
       !aparse__config_is_valid(config))
        return APARSE_ERR_INVALID_ARGUMENT;

    memset(out_scope, 0, sizeof(*out_scope));

    args_total_count = aparse__args_count(args, args_count);

    out_scope->args = args;
    out_scope->args_count = args_count;

    /* An empty scope is valid (e.g. a subcommand without arguments). */
    if(args_total_count == 0)
        return APARSE_ERR_OK;

    if(args_total_count > (size_t)-1 / sizeof(*out_scope->states))
    {
        memset(out_scope, 0, sizeof(*out_scope));
        return APARSE_ERR_SIZE_OVERFLOW;
    }

    out_scope->states = aparse__calloc(
            config,
            args_total_count,
            sizeof(*out_scope->states));
    if(!out_scope->states)
    {
        memset(out_scope, 0, sizeof(*out_scope));
        return APARSE_ERR_OUT_OF_MEMORY;
    }

    return APARSE_ERR_OK;
}


static void aparse__apply_default(const aparse_argument_t *arg)
{
    if(!arg || !arg->out_val || !arg->default_val)
        return;

    /* Subcommands have no value, and array destinations hold an aparse_array_t. */
    if(arg->kind == APARSE_ARGUMENT_SUBPARSERS || aparse__arg_is_array(arg))
        return;

    switch(arg->type)
    {
        case APARSE_TYPE_STRING:
            if(arg->size == APARSE_STRING_UNBOUNDED)
                *(const char **)arg->out_val =
                    *(const char *const *)arg->default_val;
            else
            {
                /* Never read past the end of a shorter default string. */
                const char *src = (const char *)arg->default_val;
                size_t n = 0;

                while(n < arg->size - 1 && src[n])
                    n++;
                memcpy(arg->out_val, src, n);
                ((char *)arg->out_val)[n] = '\0';
            }
            break;

        case APARSE_TYPE_UTF16_STRING:
            if(arg->size == APARSE_STRING_UNBOUNDED)
                *(const uint16_t **)arg->out_val =
                    *(const uint16_t *const *)arg->default_val;
            else
            {
                const uint16_t *src = (const uint16_t *)arg->default_val;
                size_t n = 0;

                while(n < arg->size - 1 && src[n])
                    n++;
                memcpy(arg->out_val, src, n * sizeof(uint16_t));
                ((uint16_t *)arg->out_val)[n] = 0;
            }
            break;

        default:
            memcpy(arg->out_val, arg->default_val, arg->size);
            break;
    }
}

/* Apply defaults to untouched arguments and publish final array sizes. */
static void aparse__scope_finalize_impl(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse__scope_t *scope,
        size_t *index)
{
    for(size_t i = 0; i < args_count; i++)
    {
        if(aparse__arg_is_extension(&args[i]))
        {
            aparse__scope_finalize_impl(
                    args[i].children,
                    args[i].children_count,
                    scope,
                    index);
            continue;
        }

        if(scope->states[*index].processed_count == 0)
            aparse__apply_default(&args[i]);

        if(aparse__arg_is_array(&args[i]) && args[i].out_val)
            ((aparse_array_t *)args[i].out_val)->size =
                    scope->states[*index].item_idx;

        (*index)++;
    }
}

void aparse__scope_finalize(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse__scope_t *scope)
{
    size_t index = 0;
    aparse__scope_finalize_impl(args, args_count, scope, &index);
}

void aparse__scope_destroy(
        aparse__scope_t *scope, 
        const aparse_config_t *config)
{
    if(!scope)
        return;

    aparse__free(config, scope->states);
    memset(scope, 0, sizeof(*scope));
}
