#ifndef APARSE_ARRAY_H
#define APARSE_ARRAY_H

#include <aparse/aparse.h>
#include "aparse_internal.h"

aparse_error_t aparse__array_reserve(
        aparse_array_t *array,
        const size_t elem_size,
        const size_t size,
        const aparse_config_t *config);

aparse_error_t aparse__array_append(
        aparse_array_t *array,
        const size_t elem_size,
        const void *elem,
        const aparse_config_t *config);

#endif /* APARSE_ARRAY_H */
