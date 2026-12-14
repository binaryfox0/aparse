#ifndef APARSE_ARGUMENT_H
#define APARSE_ARGUMENT_H

#include <aparse/aparse.h>

static inline bool aparse__arg_contain_subargs(
        const aparse_argument_t *arg)
{
    aparse_argument_kind_t kind = arg->kind;
    return kind == APARSE_ARGUMENT_SUBPARSER ||
        kind == APARSE_ARGUMENT_SUBPARSERS ||
        kind == APARSE_ARGUMENT_EXTENSION;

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

#endif /* APARSE_ARGUMENT_H */
