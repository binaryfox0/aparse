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

#ifndef APARSE_ARGUMENT_H
#define APARSE_ARGUMENT_H

#include <aparse/aparse.h>

#include "aparse_compiler.h"

/* Argument macros */

#define APARSE__ARG(x) ((const aparse_argument_t *)(uintptr_t)(x))

/* Argument classification */

static APARSE__INLINE bool aparse__arg_contain_subargs(
        const aparse_argument_t *arg)
{
    aparse_argument_kind_t kind = arg->kind;

    return kind == APARSE_ARGUMENT_SUBPARSER ||
        kind == APARSE_ARGUMENT_SUBPARSERS ||
        kind == APARSE_ARGUMENT_EXTENSION;
}

static APARSE__INLINE bool aparse__arg_is_builtin(
        const aparse_argument_t *arg)
{
    uintptr_t value = (uintptr_t)arg;

    return value > 0 &&
        value <= (uintptr_t)APARSE_BUILTIN_ACTION_COUNT;
}

static APARSE__INLINE bool aparse__arg_is_positional(
        const aparse_argument_t *arg)
{
    return arg && !aparse__arg_is_builtin(arg) &&
        (arg->kind == APARSE_ARGUMENT_SUBPARSERS ||
         arg->kind == APARSE_ARGUMENT_POSITIONAL);
}

/* Flags and options are the only arguments with option spellings. */
static APARSE__INLINE bool aparse__arg_is_optional(
        const aparse_argument_t *arg)
{
    return arg &&
        (arg->kind == APARSE_ARGUMENT_FLAG ||
         arg->kind == APARSE_ARGUMENT_OPTION);
}

static APARSE__INLINE bool aparse__arg_is_extension(
        const aparse_argument_t *arg)
{
    return arg &&
        (arg->kind == APARSE_ARGUMENT_EXTENSION ||
         arg->kind == APARSE_ARGUMENT_GROUP);
}

static APARSE__INLINE bool aparse__arg_is_array(
        const aparse_argument_t *arg)
{
    return arg &&
        (arg->action == APARSE_ACTION_APPEND ||
         APARSE_NARGS_MODE(arg->nargs) != APARSE_NARGS_NONE);
}

/* Argument naming */

static APARSE__INLINE const char *aparse__positional_name(
        const aparse_argument_t *arg)
{
    if(!arg)
        return "";

    if(arg->metavar)
        return arg->metavar;

    if(arg->longopt)
        return arg->longopt;

    if(arg->shortopt)
        return arg->shortopt;

    return "";
}

static APARSE__INLINE const char *aparse__arg_infer_metavar(
        const aparse_argument_t *arg)
{
    if(!arg)
        return "UNKNOWN";

    switch(arg->type)
    {
        case APARSE_TYPE_STRING:
            return "STRING";

        case APARSE_TYPE_UTF16_STRING:
            return "UTF16_STRING";

        case APARSE_TYPE_INT:
            return "INT";

        case APARSE_TYPE_UINT:
            return "UINT";

        case APARSE_TYPE_FLOAT:
            return "FLOAT";

        case APARSE_TYPE_DOUBLE:
            return "DOUBLE";

        default:
            return "UNKNOWN";
    }
}

/* Argument type formatting */

static APARSE__INLINE const char *aparse__arg_type_string(
        const aparse_argument_t *arg)
{
    if(!arg)
        return "value";

    switch(arg->type)
    {
        case APARSE_TYPE_STRING:
            return "string";

        case APARSE_TYPE_UTF16_STRING:
            return "UTF-16 string";

        case APARSE_TYPE_INT:
            return "integer";

        case APARSE_TYPE_UINT:
            return "unsigned integer";

        case APARSE_TYPE_FLOAT:
            return "floating-point number";

        case APARSE_TYPE_DOUBLE:
            return "double-precision floating-point number";

        default:
            return "unknown";
    }
}

/* Result helpers */

/* A small integer-valued arg pointer identifies a built-in action. */
static APARSE__INLINE bool aparse__result_arg_is_builtin(
        const aparse_result_t *result)
{
    uintptr_t value = 0;

    if(!result || !result->arg)
        return false;

    value = (uintptr_t)result->arg;

    return value > 0 &&
        value <= (uintptr_t)APARSE_BUILTIN_ACTION_COUNT;
}

static APARSE__INLINE const char *aparse__result_arg_display_name(
        const aparse_result_t *result,
        const aparse_config_t *config)
{
    const char *name = NULL;

    if(!result)
        return "";

    if(aparse__result_arg_is_builtin(result))
    {
        const aparse_builtin_action_t *action =
            &config->builtin_actions[(uintptr_t)result->arg];

        name = action->longopt ? action->longopt :
            (action->shortopt ? action->shortopt :
             (action->metavar ? action->metavar : ""));
    }
    else
    {
        const aparse_argument_t *arg = result->arg;

        name = arg->longopt ? arg->longopt :
            (arg->shortopt ? arg->shortopt :
             (arg->metavar ? arg->metavar : ""));
    }

    return name ? name : "";
}

/* Argument tree operations */

aparse_argument_t *aparse__args_deep_copy(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config);

void aparse__args_deep_free(
        aparse_argument_t **args,
        const size_t args_count,
        const aparse_config_t *config);

size_t aparse__args_count(
        const aparse_argument_t *args,
        const size_t args_count);

/* Argument lookup */

const aparse_argument_t *aparse__arg_find_by_name(
        const aparse_argument_t *args,
        size_t args_count,
        const char *name);

const aparse_argument_t *aparse__arg_find_corresponding(
        const aparse_argument_t *src_args,
        const size_t src_args_count,
        const aparse_argument_t *target_args,
        const size_t target_args_count,
        const aparse_argument_t *src_arg);

/* Subcommand lookup */

const aparse_argument_t *aparse__arg_find_subcomamnd(
        const aparse_argument_t *subparsers,
        const aparse_argument_t *scope_args);

#endif /* APARSE_ARGUMENT_H */