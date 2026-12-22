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

#include "aparse_argument.h"

#include <assert.h>

#include "aparse_internal.h"

/* Argument tree management */

void aparse__args_deep_free(
        aparse_argument_t **args,
        const size_t args_count,
        const aparse_config_t *config)
{
    assert(aparse__config_is_valid(config));

    if(!args || !*args)
        return;

    for(size_t i = 0; i < args_count; i++)
    {
        if(aparse__arg_contain_subargs(&(*args)[i]))
        {
            aparse__args_deep_free(
                    (void*)&(*args)[i].children,
                    (*args)[i].children_count,
                    config);
        }
    }

    aparse__free(config, *args);
    *args = NULL;
}

aparse_argument_t *aparse__args_deep_copy(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config)
{
    aparse_argument_t *out = NULL;

    assert(args);
    assert(args_count != 0);
    assert(aparse__config_is_valid(config));

    out = aparse__calloc(config, args_count, sizeof(*out));
    if(!out)
        return NULL;

    for(size_t i = 0; i < args_count; i++)
    {
        out[i] = args[i];

        /* Do not retain pointers owned by the original tree. */
        out[i].children = NULL;

        if(aparse__arg_contain_subargs(&args[i]))
        {
            out[i].children = aparse__args_deep_copy(
                    args[i].children,
                    args[i].children_count,
                    config);

            if(!out[i].children)
            {
                aparse__args_deep_free(
                        &out,
                        args_count,
                        config);

                return NULL;
            }
        }
    }

    return out;
}

/* Argument lookup */

const aparse_argument_t *aparse__arg_find_by_name(
        const aparse_argument_t *args,
        size_t args_count,
        const char *name)
{
    assert(args);
    assert(args_count != 0);
    assert(name);

    for(size_t i = 0; i < args_count; i++)
    {
        if(aparse__arg_contain_subargs(&args[i]))
        {
            const aparse_argument_t *result = aparse__arg_find_by_name(
                    args[i].children,
                    args[i].children_count,
                    name);

            if(result)
                return result;
        }

        if(
                aparse__strequal(args[i].metavar, name) ||
                aparse__strequal(args[i].shortopt, name) ||
                aparse__strequal(args[i].longopt, name))
            return &args[i];
    }

    return NULL;
}

const aparse_argument_t *aparse__arg_find_corresponding(
        const aparse_argument_t *src_args,
        const size_t src_args_count,
        const aparse_argument_t *target_args,
        const size_t target_args_count,
        const aparse_argument_t *src_arg)
{
    const aparse_argument_t *mapped_arg = NULL;

    if(!src_arg || (!src_args && src_args_count) ||
            (!target_args && target_args_count) ||
            src_args_count != target_args_count)
        return NULL;

    for(size_t i = 0; i < src_args_count; i++)
    {
        if(src_arg == &src_args[i])
            return &target_args[i];

        /*
         * Recurse into both extensions and subparsers.
         * Their children must also be mapped back to the
         * corresponding target tree.
         */
        if(!aparse__arg_contain_subargs(&src_args[i]) ||
                !aparse__arg_contain_subargs(&target_args[i]) ||
                src_args[i].children_count != target_args[i].children_count)
            continue;

        mapped_arg = aparse__arg_find_corresponding(
                src_args[i].children,
                src_args[i].children_count,
                target_args[i].children,
                target_args[i].children_count,
                src_arg);

        if(mapped_arg)
            return mapped_arg;
    }

    return NULL;
}

/* Argument tree utilities */

size_t aparse__args_count(
        const aparse_argument_t *args,
        const size_t args_count)
{
    size_t count = 0;

    for(size_t i = 0; i < args_count; i++)
    {
        if(aparse__arg_is_extension(&args[i]))
        {
            count += aparse__args_count(
                    args[i].children,
                    args[i].children_count);
        }
        else
            count++;
    }

    return count;
}

/* Subcommand lookup */

const aparse_argument_t *aparse__arg_find_subcomamnd(
        const aparse_argument_t *subparsers,
        const aparse_argument_t *args)
{
    if(!subparsers ||
       subparsers->kind != APARSE_ARGUMENT_SUBPARSERS ||
       !subparsers->children)
        return NULL;

    for(size_t i = 0; i < subparsers->children_count; i++)
    {
        if(subparsers->children[i].children == args)
            return &subparsers->children[i];
    }

    return NULL;
}