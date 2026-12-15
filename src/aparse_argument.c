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

const aparse_argument_t *aparse__arg_find_corresponding(
        const aparse_argument_t *src_args,
        const size_t src_args_count,
        const aparse_argument_t *target_args,
        const size_t target_args_count,
        const aparse_argument_t *src_arg)
{
    const aparse_argument_t *mapped_arg = NULL;

    if(!src_arg || (!src_args && src_args_count) ||
            (!target_args && target_args_count) ||
            src_args_count != target_args_count)
        return NULL;

    for(size_t i = 0; i < src_args_count; i++)
    {
        if(src_arg == &src_args[i])
            return &target_args[i];

        /*
         * Recurse into both extensions and subparsers.
         * Their children must also be mapped back to the
         * corresponding target tree.
         */
        if(!aparse__arg_contain_subargs(&src_args[i]) ||
                !aparse__arg_contain_subargs(&target_args[i]) ||
                src_args[i].children_count != target_args[i].children_count)
            continue;

        mapped_arg = aparse__arg_find_corresponding(
                src_args[i].children,
                src_args[i].children_count,
                target_args[i].children,
                target_args[i].children_count,
                src_arg);

        if(mapped_arg)
            return mapped_arg;
    }

    return NULL;
}
