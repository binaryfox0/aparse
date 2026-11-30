#include "aparse_array.h"

#include <string.h>

aparse_error_t aparse__array_reserve(
        aparse_array_t *array,
        const size_t elem_size,
        const size_t size,
        const aparse_config_t *config)
{
    size_t new_capacity = 0;
    size_t max_capacity = 0;
    void *new_data = NULL;

    if(!array || !elem_size)
        return APARSE_ERR_INVALID_ARGUMENT;
    if(size <= array->capacity)
        return APARSE_ERR_OK;

    max_capacity = (size_t)-1 / elem_size;
    if(size > max_capacity)
        return APARSE_ERR_SIZE_OVERFLOW;

    new_capacity = array->capacity ? 
        array->capacity : APARSE__MIN(4, max_capacity);
    while(new_capacity < size)
    {
        if(new_capacity > max_capacity / 2)
        {
            new_capacity = max_capacity;
            break;
        }
        new_capacity *= 2;
    }

    new_data = aparse__realloc(
            config, array->data, 
            new_capacity * elem_size);
    if(!new_data)
        return APARSE_ERR_OUT_OF_MEMORY;

    array->data = new_data;
    array->capacity = new_capacity;
    return APARSE_ERR_OK;
}

aparse_error_t aparse__array_append(
        aparse_array_t *array,
        const size_t elem_size,
        const void *elem,
        const aparse_config_t *config)
{
    aparse_error_t rc = aparse__array_reserve(
            array, elem_size, array->size + 1, config);
    if(rc != APARSE_ERR_OK)
        return rc;

    memcpy((uint8_t*)array->data + elem_size * array->size, elem, elem_size);
    array->size++;
    return APARSE_ERR_OK;
}
