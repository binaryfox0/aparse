#include <aparse/aparse.h>

#include <string.h>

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

bool aparse_verify_enum(
        const aparse_argument_t *arg,
        const void *value,
        char *out_errmsg,
        size_t errmsg_size,
        void *userdata)
{
    const aparse_enum_t *enumeration = userdata;

    const char *string = arg->size == APARSE_STRING_UNBOUNDED
        ? *(const char * const *)value
        : value;

    if(!string || !enumeration)
        return false;

    /* Check whether the value is valid. */
    for(size_t i = 0; i < enumeration->count; i++)
    {
        const char *name = enumeration->values[i].name;

        if(name && strcmp(string, name) == 0)
            return true;
    }

    /* prioritize user-supplied error message */
    if(enumeration->verify_errmsg)
    {
        snprintf(out_errmsg, errmsg_size, "%s", enumeration->verify_errmsg);
        return false;
    }
    

    {
        size_t offset = 0;

    #define APPEND(str, len) do { \
            size_t n = (len); \
            size_t available = errmsg_size - offset - 1; \
            if(n > available) n = available; \
            memcpy(out_errmsg + offset, (str), n); \
            offset += n; \
            out_errmsg[offset] = '\0'; \
        } while(0)

        static const char prefix[] = "invalid enum value: ";

        out_errmsg[0] = '\0';
        APPEND(prefix, sizeof(prefix) - 1);
        APPEND(string, strlen(string));

        APPEND("; expected one of: ", sizeof("; expected one of: ") - 1);

        bool first = true;

        for(size_t i = 0; i < enumeration->count; i++)
        {
            const char *name = enumeration->values[i].name;

            if(!name)
                continue;

            if(!first)
                APPEND(", ", 2);

            APPEND(name, strlen(name));
            first = false;
        }

    #undef APPEND
    }
    return false;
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
