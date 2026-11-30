#ifndef APARSE_SCOPE_H
#define APARSE_SCOPE_H

#include <stddef.h>
#include <aparse/aparse.h>

typedef struct
{
    size_t processed_count;
    size_t item_idx;
} aparse__argument_state_t;

typedef struct
{
    const aparse_argument_t *args;
    size_t args_count;
    aparse__argument_state_t *states;
} aparse__scope_t;

aparse_error_t aparse__scope_create(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config,
        aparse__scope_t *out_scope);

void aparse__scope_finalize(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse__scope_t *scope);

void aparse__scope_destroy(
        aparse__scope_t *scope, 
        const aparse_config_t *config);

#endif /* APARSE_SCOPE_H */
