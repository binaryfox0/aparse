#ifndef APARSE_VALUES_H
#define APARSE_VALUES_H

#include <aparse/aparse.h>

aparse_error_t aparse__value_error(
        aparse_result_t *result,
        const aparse_argument_t *arg,
        const char *value,
        const aparse_user_error_t error);

aparse_error_t aparse__increment_integer(const aparse_argument_t *arg);

aparse_error_t aparse__process_primitive(
        const aparse_argument_t *arg,
        const char *carg,
        aparse_result_t *result);

#endif /* APARSE_VALUES_H */