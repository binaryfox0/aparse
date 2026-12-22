#ifndef APARSE_ARGUMENT_H
#define APARSE_ARGUMENT_H

#include <aparse/aparse.h>
#include "aparse_compiler.h"

#define APARSE__ARG(x) ((const aparse_argument_t *)(uintptr_t)(x))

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
    return value > 0 && value <= (uintptr_t)APARSE_BUILTIN_ACTION_COUNT;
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

/* Name of a positional/command as shown to the user: metavar wins. */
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

static APARSE__INLINE bool aparse__arg_is_array(const aparse_argument_t *arg)
{
    return arg && arg->action == APARSE_ACTION_APPEND || 
            APARSE_NARGS_MODE(arg->nargs) != APARSE_NARGS_NONE;
}

static APARSE__INLINE bool aparse__arg_is_extension(const aparse_argument_t *arg)
{
    return arg && (arg->kind == APARSE_ARGUMENT_EXTENSION ||
            arg->kind == APARSE_ARGUMENT_GROUP);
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


aparse_argument_t *aparse__args_deep_copy(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config);

void aparse__args_deep_free(
        aparse_argument_t **args,
        const size_t args_count,
        const aparse_config_t *config);

const aparse_argument_t *aparse__arg_find_by_name(
        const aparse_argument_t *args,
        size_t args_count,
        const char *name);

size_t aparse__args_count(
        const aparse_argument_t *args,
        const size_t args_count);

const aparse_argument_t *aparse__arg_find_corresponding(
        const aparse_argument_t *src_args,
        const size_t src_args_count,
        const aparse_argument_t *target_args,
        const size_t target_args_count,
        const aparse_argument_t *src_arg);

#endif /* APARSE_ARGUMENT_H */
