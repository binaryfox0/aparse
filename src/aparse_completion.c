/*
 * MIT License
 *
 * Copyright (c) 2026 binaryfox0
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <stdio.h>
#include <string.h>
#include <assert.h>

#include "aparse_internal.h"
#include "aparse_array.h"
#include "aparse_completion_priv.h"

static const char *aparse__completion_shell_from_string(
        const aparse_completion_shell_t shell)
{
    const char * strings[APARSE_COMPLETION_COUNT] =
    {
        [APARSE_COMPLETION_NONE] = "none",
        [APARSE_COMPLETION_BASH] = "bash"
    };
    return strings[shell];
}

static bool aparse__write_bash_quoted(const char *value)
{
    const char *p = value;

    if(fputc('\'', stdout) == EOF)
        return false;

    while(*p != '\0')
    {
        if(*p == '\'')
        {
            if(fputs("'\\''", stdout) == EOF)
                return false;
        }
        else if(fputc((unsigned char)*p, stdout) == EOF)
        {
            return false;
        }

        ++p;
    }

    return fputc('\'', stdout) != EOF;
}

static unsigned int aparse__completion_function_hash(const char *command)
{
    const unsigned char *p = (const unsigned char *)command;
    unsigned int hash = 2166136261u;

    while(*p != '\0')
    {
        hash ^= (unsigned int)*p++;
        hash *= 16777619u;
    }

    return hash;
}

static void aparse__print_bash_completion_script(const aparse_result_t *result)
{
    char program_name[APARSE__PROGRAM_NAME_MAX] = {0};
    const char *command = NULL;
    unsigned int function_hash = 0;

    command = result->program;
    if(!command || command[0] == '\0')
    {
        aparse_get_program_name(program_name, sizeof(program_name));
        command = program_name;
    }

    if(command[0] == '\0')
    {
        APARSE__ERROR("aparse", "cannot determine completion command name");
        return;
    }

    function_hash = aparse__completion_function_hash(command);

    printf("_aparse_completion_%08x()\n", function_hash);
    fputs("{\n", stdout);
    fputs("    local _aparse_candidate\n", stdout);
    fputs("    COMPREPLY=()\n", stdout);
    fputs("\n", stdout);
    fputs("    while IFS= read -r -d '' _aparse_candidate; do\n", stdout);
    fputs("        COMPREPLY+=(\"$_aparse_candidate\")\n", stdout);
    fputs("    done < <(\n", stdout);
    fputs("        command -- ", stdout);
    if(!aparse__write_bash_quoted(command))
        return;
    fputs(" __complete bash \\\n", stdout);
    fputs("            \"$COMP_CWORD\" \\\n", stdout);
    fputs("            \"$COMP_POINT\" \\\n", stdout);
    fputs("            \"$COMP_LINE\" \\\n", stdout);
    fputs("            \"$COMP_WORDBREAKS\" \\\n", stdout);
    fputs("            \"${COMP_WORDS[@]}\" 2>/dev/null\n", stdout);
    fputs("    )\n", stdout);
    fputs("\n", stdout);
    fputs("    return 0\n", stdout);
    fputs("}\n", stdout);
    fputs("complete -o default -F _aparse_completion_", stdout);
    printf("%08x", function_hash);
    fputs(" -- ", stdout);
    if(!aparse__write_bash_quoted(command))
        return;
    fputc('\n', stdout);
}

void aparse_print_completion_script(const aparse_result_t *result)
{
    if(!result ||
       result->user_error != APARSE_UERR_BUILTIN_ACTION ||
       result->builtin_action != APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
    {
        APARSE__ERROR("aparse", "result does not contain a completion-script request");
        return;
    }

    switch(result->completion.shell)
    {
        case APARSE_COMPLETION_BASH:
            aparse__print_bash_completion_script(result);
            break;

        case APARSE_COMPLETION_NONE:
        case APARSE_COMPLETION_COUNT:
        default:
            APARSE__ERROR("aparse", "unsupported completion shell: \"%s\"", 
                    aparse__completion_shell_from_string(result->completion.shell));
            break;
    }
}

/* ========================================================================= */
/* MARK: Candidate generation                                                */
/* ========================================================================= */

static bool aparse__completion_write_candidate(
        const char *prefix,
        const char *candidate)
{
    size_t prefix_length = 0;
    size_t candidate_length = 0;

    assert(prefix);
    if(!candidate)
        return true;

    prefix_length = strlen(prefix);
    candidate_length = strlen(candidate);

    if(candidate_length < prefix_length ||
       strncmp(prefix, candidate, prefix_length) != 0)
        return true;

    if(fwrite(candidate, 1, candidate_length, stdout) != candidate_length)
        return false;

    return fputc('\0', stdout) != EOF;
}

typedef struct
{
    FILE *file;
    const char *prefix;
    const char *output_prefix;
    size_t output_prefix_length;
} aparse__completion_emit_context_t;

static bool aparse__completion_emit_candidate(
        void *userdata,
        const char *candidate)
{
    const aparse__completion_emit_context_t *context = userdata;
    size_t prefix_length = 0;
    size_t candidate_length = 0;

    if(!context || !context->file || !context->prefix || !candidate)
        return false;

    prefix_length = strlen(context->prefix);
    candidate_length = strlen(candidate);

    if(candidate_length < prefix_length ||
       strncmp(context->prefix, candidate, prefix_length) != 0)
        return true;

    if(context->output_prefix_length > 0 &&
       fwrite(
           context->output_prefix,
           1,
           context->output_prefix_length,
           context->file) != context->output_prefix_length)
        return false;

    if(fwrite(candidate, 1, candidate_length, context->file) != candidate_length)
        return false;

    return fputc('\0', context->file) != EOF;
}

static bool aparse__completion_emit_values(
        void *userdata,
        const char *const *values,
        size_t value_count)
{
    if(!userdata || (!values && value_count > 0))
        return false;

    for(size_t i = 0; i < value_count; i++)
    {
        if(!aparse__completion_emit_candidate(userdata, values[i]))
            return false;
    }

    return true;
}

static bool aparse__completion_invoke(
        FILE *file,
        const aparse_argument_t *arg,
        const char *prefix,
        const char *output_prefix,
        size_t output_prefix_length)
{
    aparse__completion_emit_context_t context = {0};

    if(!file || !arg || !prefix)
        return false;

    if(!arg->completion_fn)
        return true;

    context.file = file;
    context.prefix = prefix;
    context.output_prefix = output_prefix;
    context.output_prefix_length = output_prefix_length;

    return arg->completion_fn(
            arg->userdata,
            arg,
            prefix,
            aparse__completion_emit_candidate,
            &context);
}

static const aparse_argument_t *aparse__completion_find_option_impl(
        const aparse_argument_t *args,
        size_t args_count,
        const char *name,
        size_t name_length)
{
    if(!args || !name)
        return NULL;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];
        const char *options[2] = { arg->shortopt, arg->longopt };

        if(arg->kind == APARSE_ARGUMENT_EXTENSION)
        {
            const aparse_argument_t *found =
                aparse__completion_find_option_impl(
                    arg->children,
                    arg->children_count,
                    name,
                    name_length);

            if(found)
                return found;

            continue;
        }

        /* The parser accepts `name=value` only for value-taking options. */
        if(arg->kind != APARSE_ARGUMENT_OPTION)
            continue;

        for(size_t j = 0; j < sizeof(options) / sizeof(options[0]); j++)
        {
            if(options[j] && strlen(options[j]) == name_length &&
               memcmp(options[j], name, name_length) == 0)
                return arg;
        }
    }

    return NULL;
}

static const aparse_argument_t *aparse__completion_find_option(
        const aparse_result_t *result,
        const char *name,
        size_t name_length)
{
    size_t frame_count = 0;

    if(!result || !name)
        return NULL;

    frame_count = result->stack_frame_count;
    if(frame_count > APARSE_MAX_DEPTH)
        frame_count = APARSE_MAX_DEPTH;

    while(frame_count > 0)
    {
        const aparse_stack_frame_t *frame = &result->stack[--frame_count];
        const aparse_argument_t *arg = aparse__completion_find_option_impl(
            frame->args,
            frame->args_count,
            name,
            name_length);

        if(arg)
            return arg;
    }

    return NULL;
}

static aparse_builtin_action_kind_t aparse__completion_find_builtin(
        const aparse_config_t *config,
        const char *name,
        size_t name_length)
{
    if(!config || !name)
        return APARSE_BUILTIN_ACTION_NONE;

    for(size_t i = 0; i < APARSE_BUILTIN_ACTION_COUNT; i++)
    {
        const aparse_builtin_action_t *action = &config->builtin_actions[i];

        if((action->shortopt && strlen(action->shortopt) == name_length &&
            memcmp(action->shortopt, name, name_length) == 0) ||
           (action->longopt && strlen(action->longopt) == name_length &&
            memcmp(action->longopt, name, name_length) == 0))
            return (aparse_builtin_action_kind_t)i;
    }

    return APARSE_BUILTIN_ACTION_NONE;
}

static bool aparse__completion_add_candidate(
        aparse_array_t *candidates,
        const char *candidate,
        const aparse_config_t *config)
{
    const char *const *items = NULL;

    if(!candidates || !candidate || !config)
        return false;

    items = (const char *const *)candidates->data;
    for(size_t i = 0; i < candidates->size; i++)
    {
        if(strcmp(items[i], candidate) == 0)
            return true;
    }

    return aparse__array_append(
            candidates,
            sizeof(candidate),
            &candidate,
            config) == APARSE_ERR_OK;
}

static bool aparse__completion_collect_options(
        aparse_array_t *candidates,
        const aparse_argument_t *args,
        size_t args_count,
        const aparse_config_t *config)
{
    if(!candidates || (!args && args_count > 0) || !config)
        return false;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];

        if(arg->kind == APARSE_ARGUMENT_EXTENSION)
        {
            if(!aparse__completion_collect_options(
                    candidates,
                    arg->children,
                    arg->children_count,
                    config))
                return false;

            continue;
        }

        if(arg->kind != APARSE_ARGUMENT_OPTION &&
           arg->kind != APARSE_ARGUMENT_FLAG)
            continue;

        if(arg->shortopt &&
           !aparse__completion_add_candidate(
                candidates, arg->shortopt, config))
            return false;

        if(arg->longopt &&
           !aparse__completion_add_candidate(
                candidates, arg->longopt, config))
            return false;
    }

    return true;
}

static bool aparse__completion_collect_subcommands(
        aparse_array_t *candidates,
        const aparse_argument_t *args,
        size_t args_count,
        const aparse_config_t *config)
{
    if(!candidates || (!args && args_count > 0) || !config)
        return false;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];

        if(arg->kind == APARSE_ARGUMENT_EXTENSION)
        {
            if(!aparse__completion_collect_subcommands(
                    candidates,
                    arg->children,
                    arg->children_count,
                    config))
                return false;

            continue;
        }

        if(arg->kind != APARSE_ARGUMENT_SUBPARSERS || !arg->children)
            continue;

        for(size_t j = 0; j < arg->children_count; j++)
        {
            const aparse_argument_t *command = &arg->children[j];

            if(command->kind == APARSE_ARGUMENT_SUBPARSER &&
               command->longopt &&
               !aparse__completion_add_candidate(
                    candidates, command->longopt, config))
                return false;
        }
    }

    return true;
}

static bool aparse__completion_result_arg_is_builtin(
        const aparse_result_t *result)
{
    uintptr_t value = 0;

    if(!result || !result->arg)
        return false;

    value = (uintptr_t)result->arg;
    return value > 0 && value <= (uintptr_t)APARSE_BUILTIN_ACTION_COUNT;
}

static bool aparse__completion_value_is_pending(
        const aparse_result_t *result)
{
    if(!result)
        return false;

    return result->user_error == APARSE_UERR_MISSING_VALUE ||
        (result->user_error == APARSE_UERR_VERIFICATION &&
         result->value && strcmp(result->value, "=") == 0);
}

void aparse__print_completion_to_file(
        FILE *file,
        const aparse_result_t *result,
        const char *prefix,
        const aparse_config_t *config)
{
    static const char *const completion_shells[] = { "bash" };
    aparse_array_t candidates = {0};
    const aparse_argument_t *value_arg = NULL;
    const char *equal = NULL;
    const char *const *items = NULL;
    size_t frame_count = 0;
    size_t option_length = 0;
    bool value_pending = false;
    bool success = true;

    if(!file || !result || !prefix)
        return;

    if(!config)
        config = &aparse_default_config;

    if(!aparse__config_is_valid(config))
    {
        APARSE__ERROR("aparse", "invalid completion allocator configuration");
        return;
    }

    /*
     * An attached value belongs to an option only when the text before '='
     * exactly matches an option definition in an active scope. This avoids
     * treating ordinary positional text containing '=' as option syntax.
     */
    equal = strchr(prefix, '=');
    if(equal)
    {
        option_length = (size_t)(equal - prefix);
        if(aparse__completion_find_builtin(
                    config, prefix, option_length) ==
                APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
        {
            aparse__completion_emit_context_t emit_context = {0};

            emit_context.file = file;
            emit_context.prefix = equal + 1;
            emit_context.output_prefix = prefix;
            emit_context.output_prefix_length = option_length + 1;

            if(!aparse__completion_emit_values(
                    &emit_context,
                    completion_shells,
                    sizeof(completion_shells) / sizeof(completion_shells[0])))
                APARSE__ERROR("aparse", "failed to write completion values");

            return;
        }

        value_arg = aparse__completion_find_option(
                result, prefix, option_length);

        if(value_arg)
        {
            if(!aparse__completion_invoke(
                    file,
                    value_arg,
                    equal + 1,
                    prefix,
                    option_length + 1))
                APARSE__ERROR("aparse", "completion callback failed");

            return;
        }
    }

    value_pending = aparse__completion_value_is_pending(result);
    if(value_pending && aparse__completion_result_arg_is_builtin(result))
    {
        if(result->builtin_action ==
                APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
        {
            aparse__completion_emit_context_t emit_context = {0};

            emit_context.file = file;
            emit_context.prefix = prefix;
            if(!aparse__completion_emit_values(
                    &emit_context,
                    completion_shells,
                    sizeof(completion_shells) / sizeof(completion_shells[0])))
                APARSE__ERROR("aparse", "failed to write completion values");
        }

        return;
    }

    /*
     * The parser identifies a pending value from the matched definition,
     * not from the spelling of the current word. Value and option candidates
     * are both useful: the parser accepts another recognized option instead
     * of consuming it as the pending value.
     */
    if(value_pending)
    {
        value_arg = result->arg;
        if(value_arg && value_arg->completion_fn &&
           !aparse__completion_invoke(
                file, value_arg, prefix, NULL, 0))
            APARSE__ERROR("aparse", "completion callback failed");
    }
    else if(result->user_error == APARSE_UERR_MISSING_POSITIONAL)
    {
        value_arg = result->arg;
        if(value_arg && value_arg->completion_fn &&
           !aparse__completion_invoke(
                file, value_arg, prefix, NULL, 0))
            APARSE__ERROR("aparse", "completion callback failed");
    }

    /* Built-in actions are matched before user arguments by the parser. */
    frame_count = result->stack_frame_count;
    if(frame_count > APARSE_MAX_DEPTH)
        frame_count = APARSE_MAX_DEPTH;

    /* Every active parser frame contributes its options; extensions flatten. */
    for(size_t i = frame_count; success && i > 0; i--)
    {
        const aparse_stack_frame_t *frame = &result->stack[i - 1];

        success = aparse__completion_collect_options(
                &candidates,
                frame->args,
                frame->args_count,
                config);
    }

    /* The deepest active scope owns the next subcommand selector. */
    if(success && frame_count > 0)
    {
        const aparse_stack_frame_t *frame = &result->stack[frame_count - 1];

        success = aparse__completion_collect_subcommands(
                &candidates,
                frame->args,
                frame->args_count,
                config);
    }

    if(success)
    {
        items = (const char *const *)candidates.data;

        for(size_t i = 0; i < candidates.size; i++)
        {
            if(!aparse__completion_write_candidate(prefix, items[i]))
            {
                APARSE__ERROR("aparse", "failed to write completion candidate");
                break;
            }
        }
    }
    else
    {
        APARSE__ERROR("aparse", "failed to allocate completion candidates");
    }

    aparse_destroy_array(&candidates, config);
}

void aparse_print_completion(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_result_t *result,
        const aparse_config_t *config)
{
    static const char *const completion_shells[] = { "bash" };
    const aparse_completion_t *completion = NULL;
    aparse__persistent_state_t persistent = {0};
    aparse_result_t completion_result = {0};
    aparse_error_t completion_rc = APARSE_ERR_OK;
    const aparse_argument_t *value_arg = NULL;
    const char *current_word = NULL;
    const char *equal = NULL;
    size_t frame_count = 0;
    size_t option_length = 0;
    bool value_pending = false;
    bool success = true;

    if(!result)
        return;

    if(!config)
        config = &aparse_default_config;

    completion = &result->completion;

    if(completion->current_word >= completion->words.size)
        return;

    current_word = aparse_array_get(
            &completion->words,
            const char *,
            completion->current_word);

    if(!current_word)
        return;

    persistent.argc = completion->words.size;
    persistent.argv = completion->words.data;
    persistent.config = config;
    persistent.parse_mode = APARSE__PARSE_MODE_DRY_RUN;
    persistent.current_idx = 1;

    completion_rc = aparse__parse_recursive(
            args,
            args_count,
            &completion_result.subcommand_root,
            &persistent,
            &completion_result);

    if(completion_rc != APARSE_ERR_OK &&
       completion_rc != APARSE_ERR_USER)
    {
        APARSE__ERROR(
                "aparse",
                "failed to parse completion context: %s",
                aparse_strerror(completion_rc));
        goto cleanup;
    }

    /*
     * An attached value belongs to an option only when the text before '='
     * exactly matches an option definition in an active scope.
     */
    equal = strchr(current_word, '=');
    if(equal)
    {
        option_length = (size_t)(equal - current_word);

        if(aparse__completion_find_builtin(
                    config,
                    current_word,
                    option_length) ==
                APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
        {
            aparse__completion_emit_context_t emit_context = {0};

            emit_context.prefix = equal + 1;
            emit_context.output_prefix = current_word;
            emit_context.output_prefix_length = option_length + 1;

            if(!aparse__completion_emit_values(
                    &emit_context,
                    completion_shells,
                    sizeof(completion_shells) /
                        sizeof(completion_shells[0])))
                APARSE__ERROR("aparse", "failed to write completion values");

            goto cleanup;
        }

        value_arg = aparse__completion_find_option(
                &completion_result,
                current_word,
                option_length);

        if(value_arg)
        {
            if(!aparse__completion_invoke(
                    stdout,
                    value_arg,
                    equal + 1,
                    current_word,
                    option_length + 1))
                APARSE__ERROR("aparse", "completion callback failed");

            goto cleanup;
        }
    }

    value_pending = aparse__completion_value_is_pending(
            &completion_result);

    if(value_pending &&
       aparse__completion_result_arg_is_builtin(&completion_result))
    {
        if(completion_result.builtin_action ==
                APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
        {
            aparse__completion_emit_context_t emit_context = {0};

            emit_context.prefix = current_word;

            if(!aparse__completion_emit_values(
                    &emit_context,
                    completion_shells,
                    sizeof(completion_shells) /
                        sizeof(completion_shells[0])))
                APARSE__ERROR("aparse", "failed to write completion values");
        }

        goto cleanup;
    }

    if(value_pending ||
       completion_result.user_error == APARSE_UERR_MISSING_POSITIONAL)
    {
        value_arg = completion_result.arg;

        if(value_arg && value_arg->completion_fn &&
           !aparse__completion_invoke(
                stdout,
                value_arg,
                current_word,
                NULL,
                0))
            APARSE__ERROR("aparse", "completion callback failed");
    }

    /* Built-in actions are available alongside user-defined options. */
    for(size_t i = 0; i < APARSE_BUILTIN_ACTION_COUNT; i++)
    {
        const aparse_builtin_action_t *action =
            &config->builtin_actions[i];

        if(!aparse__completion_write_candidate(
                    current_word,
                    action->shortopt) ||
           !aparse__completion_write_candidate(
                    current_word,
                    action->longopt))
        {
            APARSE__ERROR("aparse", "failed to write completion candidate");
            goto cleanup;
        }
    }

    frame_count = completion_result.stack_frame_count;
    if(frame_count > APARSE_MAX_DEPTH)
        frame_count = APARSE_MAX_DEPTH;

    /* Every active parser frame contributes its options. */
    for(size_t i = frame_count; success && i > 0; i--)
    {
        const aparse_stack_frame_t *frame =
            &completion_result.stack[i - 1];

        for(size_t j = 0; j < frame->args_count; j++)
        {
            const aparse_argument_t *arg = &frame->args[j];

            if(!aparse__completion_write_candidate(
                        current_word,
                        arg->shortopt) ||
               !aparse__completion_write_candidate(
                        current_word,
                        arg->longopt))
            {
                success = false;
                break;
            }
        }
    }

    if(!success)
    {
        APARSE__ERROR("aparse", "failed to write completion candidate");
        goto cleanup;
    }

    /*
     * A missing SUBPARSERS argument identifies the next command selector.
     */
    if(completion_result.missing_args.size > 0)
    {
        const aparse_argument_t *missing_arg = aparse_array_get(
                &completion_result.missing_args,
                const aparse_argument_t *,
                0);

        if(missing_arg &&
           missing_arg->kind == APARSE_ARGUMENT_SUBPARSERS)
        {
            for(size_t i = 0; i < missing_arg->children_count; i++)
            {
                const aparse_argument_t *subparser =
                    &missing_arg->children[i];

                if(subparser->kind == APARSE_ARGUMENT_SUBPARSER &&
                   !aparse__completion_write_candidate(
                        current_word,
                        subparser->longopt))
                {
                    APARSE__ERROR(
                            "aparse",
                            "failed to write completion candidate");
                    break;
                }
            }
        }
    }

cleanup:
    aparse_destroy_result(&completion_result, config);
}

void aparse__destroy_completion(
        aparse_completion_t *completion,
        const aparse_config_t *config)
{
    aparse_destroy_array(&completion->words, config);
    *completion = (aparse_completion_t){0};
}
