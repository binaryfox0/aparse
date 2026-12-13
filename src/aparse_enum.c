#include <aparse/aparse.h>

#include "aparse_internal.h"

bool aparse_enum_name_to_value(
        const aparse_enum_t *enumeration,
        const char *name,
        intmax_t *out_value)
{
    if(!enumeration || !name || !out_value)
        return false;

    for(size_t i = 0; i < enumeration->count; i++)
    {
        const aparse_enum_value_t *enum_value = 
            &enumeration->values[i];
        
        if(!enum_value->name)
            continue;

        if(strcmp(name, enum_value->name) == 0)
        {
            *out_value = enum_value->value;
            return true;
        }
    }
    return false;
}

aparse_verify_result_t aparse_verify_enum(
        void *userdata,
        const aparse_argument_t *arg,
        const void *value)
{
    const aparse_enum_t *enumeration = userdata;
    const char *string_value = arg->size == APARSE_STRING_UNBOUNDED ? 
        *(const char * const *)value : value;

    for(size_t i = 0; i < enumeration->count; i++)
    {
        const aparse_enum_value_t *enum_value = 
                &enumeration->values[i];

        if(!enum_value->name)
            continue;

        if(strcmp(string_value, enum_value->name) == 0)
            return NULL;
    }
    return enumeration->verify_errmsg;
}

bool aparse_completion_enum(
        void *userdata,
        const aparse_argument_t *arg,
        const char *prefix,
        aparse_completion_emit_fn emit_fn,
        void *emit_userdata)
{
    return false; 
}
