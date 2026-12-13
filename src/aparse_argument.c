#include "aparse_argument.h"

#include <assert.h>
#include "aparse_internal.h"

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
                    args[i].children, args[i].children_count,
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

size_t aparse__args_count(
        const aparse_argument_t *args,
        const size_t args_count)
{
    size_t count = 0;
    for(size_t i = 0; i < args_count; i++)
    {
        if(args[i].kind == APARSE_ARGUMENT_EXTENSION)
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
