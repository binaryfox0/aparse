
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
#include "aparse_output.h"
#include "aparse_argument.h"
#include "aparse_array.h"
#include "aparse_completion_priv.h"

/* ========================================================================= */
/* MARK: Completion script                                                  */
/* ========================================================================= */

static const char *aparse__completion_shell_from_string(
        const aparse_completion_shell_t shell)
{
    const char *strings[APARSE_COMPLETION_COUNT] =
    {
        [APARSE_COMPLETION_NONE] = "none",
        [APARSE_COMPLETION_BASH] = "bash"
    };

    if(shell < 0 || shell >= APARSE_COMPLETION_COUNT)
        return "unknown";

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

static void aparse__print_bash_completion_script(
        const aparse_result_t *result)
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
    fputs("            \"${COMP_WORDS[@]}\"\n", stdout);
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
        APARSE__ERROR(
                "aparse",
                "result does not contain a completion-script request");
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
            APARSE__ERROR(
                    "aparse",
                    "unsupported completion shell: \"%s\"",
                    aparse__completion_shell_from_string(
                        result->completion.shell));
            break;
    }
}

/* ========================================================================= */
/* MARK: Candidate generation                                               */
/* ========================================================================= */

typedef struct
{
    FILE *file;
    const char *prefix;
    const char *output_prefix;
    size_t output_prefix_length;
    aparse_array_t *seen;
    const aparse_config_t *config;
} aparse__completion_emit_context_t;

/*
 * The array stores complete emitted candidates as consecutive NUL-terminated
 * strings. Keeping copies is necessary because completion callbacks may pass
 * temporary strings whose lifetime ends when the callback returns.
 */
static bool aparse__completion_emit_candidate(
        void *userdata,
        const char *candidate)
{
    const aparse__completion_emit_context_t *context = userdata;
    const char *seen_candidate = NULL;
    size_t prefix_length = 0;
    size_t candidate_length = 0;
    size_t output_length = 0;
    size_t required_size = 0;
    size_t offset = 0;
    size_t total_length = 0;

    if(!context || !context->file || !context->prefix ||
       !context->seen || !context->config)
        return false;

    if(!candidate)
        return true;

    prefix_length = strlen(context->prefix);
    candidate_length = strlen(candidate);

    if(candidate_length < prefix_length ||
       memcmp(context->prefix, candidate, prefix_length) != 0)
        return true;

    if(context->output_prefix_length > 0 && !context->output_prefix)
        return false;

    output_length = context->output_prefix_length;

    /* Check the combined size before allocating or writing anything. */
    if(output_length > (size_t)-1 - candidate_length - 1)
        return false;

    total_length = output_length + candidate_length;

    if(context->seen->size > (size_t)-1 - total_length - 1)
        return false;

    required_size = context->seen->size + total_length + 1;

    /*
     * Compare complete output candidates rather than their unprefixed values.
     * This also handles duplicates coming from different completion sources.
     */
    while(offset < context->seen->size)
    {
        seen_candidate =
            (const char *)context->seen->data + offset;

        if(strlen(seen_candidate) == total_length &&
           (output_length == 0 ||
            memcmp(
                seen_candidate,
                context->output_prefix,
                output_length) == 0) &&
           memcmp(
                seen_candidate + output_length,
                candidate,
                candidate_length) == 0)
            return true;

        offset += strlen(seen_candidate) + 1;
    }

    if(aparse__array_reserve(
                context->seen,
                sizeof(char),
                required_size,
                context->config) != APARSE_ERR_OK)
        return false;

    /*
     * Store the candidate before emitting it. This gives every source the
     * same de-duplication behavior without requiring separate candidate lists.
     */
    if(output_length > 0)
    {
        memcpy(
            (char *)context->seen->data + context->seen->size,
            context->output_prefix,
            output_length);
    }

    memcpy(
        (char *)context->seen->data + context->seen->size + output_length,
        candidate,
        candidate_length);

    ((char *)context->seen->data)[required_size - 1] = '\0';
    context->seen->size = required_size;

    if(output_length > 0 &&
       fwrite(
           context->output_prefix,
           1,
           output_length,
           context->file) != output_length)
        return false;

    if(candidate_length > 0 &&
       fwrite(candidate, 1, candidate_length, context->file) !=
           candidate_length)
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
        const aparse_argument_t *arg,
        const char *prefix,
        const char *output_prefix,
        size_t output_prefix_length,
        aparse_array_t *seen,
        const aparse_config_t *config)
{
    aparse__completion_emit_context_t context = {0};

    if(!arg || !prefix || !seen || !config)
        return false;

    if(!arg->completion_fn)
        return true;

    context.file = stdout;
    context.prefix = prefix;
    context.output_prefix = output_prefix;
    context.output_prefix_length = output_prefix_length;
    context.seen = seen;
    context.config = config;

    return arg->completion_fn(
            arg->userdata,
            arg,
            prefix,
            aparse__completion_emit_candidate,
            &context);
}

/*
 * Emit option spellings from an argument array, including nested extensions.
 * Extensions are transparent to parsing, so completion must search them too.
 */
static bool aparse__completion_emit_arguments(
        aparse__completion_emit_context_t *context,
        const aparse_argument_t *args,
        size_t args_count)
{
    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];
        if(aparse__arg_is_extension(arg))
        {
            if(!aparse__completion_emit_arguments(
                        context, arg->children, arg->children_count))
                return false;

            continue;
        }

        if(!aparse__completion_emit_candidate(context, arg->shortopt) ||
           !aparse__completion_emit_candidate(context, arg->longopt))
            return false;
    }

    return true;
}


/* ========================================================================= */
/* MARK: Argument lookup                                                    */
/* ========================================================================= */

static const aparse_argument_t *aparse__completion_find_option_impl(
        const aparse_argument_t *args,
        size_t args_count,
        const char *name,
        size_t name_length)
{
    const aparse_argument_t *arg = NULL;
    const aparse_argument_t *found = NULL;
    const char *options[2] = {0};

    if(!args || !name)
        return NULL;

    for(size_t i = 0; i < args_count; i++)
    {
        arg = &args[i];
        if(aparse__arg_is_extension(arg))
        {
            found = aparse__completion_find_option_impl(
                    arg->children,
                    arg->children_count,
                    name,
                    name_length);

            if(found)
                return found;

            continue;
        }

        /* Only value-taking options can own an attached `name=value`. */
        if(arg->kind != APARSE_ARGUMENT_OPTION)
            continue;

        options[0] = arg->shortopt;
        options[1] = arg->longopt;

        for(size_t j = 0; j < sizeof(options) / sizeof(options[0]); j++)
        {
            if(options[j] &&
               strlen(options[j]) == name_length &&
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
    const aparse_stack_frame_t *frame = NULL;
    const aparse_argument_t *arg = NULL;
    size_t frame_count = 0;

    if(!result || !name)
        return NULL;

    frame_count = result->stack_frame_count;
    if(frame_count > APARSE_MAX_DEPTH)
        frame_count = APARSE_MAX_DEPTH;

    /*
     * Search from the innermost frame outward. An inner scope takes precedence
     * over an outer scope when option names overlap.
     */
    while(frame_count > 0)
    {
        frame = &result->stack[--frame_count];

        arg = aparse__completion_find_option_impl(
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
    const aparse_builtin_action_t *action = NULL;

    if(!config || !name)
        return APARSE_BUILTIN_ACTION_NONE;

    for(size_t i = 0; i < APARSE_BUILTIN_ACTION_COUNT; i++)
    {
        action = &config->builtin_actions[i];

        if((action->shortopt &&
            strlen(action->shortopt) == name_length &&
            memcmp(action->shortopt, name, name_length) == 0) ||
           (action->longopt &&
            strlen(action->longopt) == name_length &&
            memcmp(action->longopt, name, name_length) == 0))
            return (aparse_builtin_action_kind_t)i;
    }

    return APARSE_BUILTIN_ACTION_NONE;
}

/* ========================================================================= */
/* MARK: Completion state                                                   */
/* ========================================================================= */

static bool aparse__completion_value_is_pending(
        const aparse_result_t *result)
{
    if(!result)
        return false;

    return result->user_error == APARSE_UERR_MISSING_VALUE ||
        (result->user_error == APARSE_UERR_VERIFICATION &&
         result->value && strcmp(result->value, "=") == 0);
}

void aparse_print_completion(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_result_t *result,
        const aparse_config_t *config)
{
    static const char *const completion_shells[] = { "bash" };

    const aparse_completion_t *completion = NULL;
    const aparse_argument_t *value_arg = NULL;
    const aparse_argument_t *subparser = NULL;
    const aparse_builtin_action_t *action = NULL;
    const aparse_stack_frame_t *frame = NULL;
    const char *current_word = NULL;
    const char *equal = NULL;

    aparse__persistent_state_t persistent = {0};
    aparse_result_t completion_result = {0};
    aparse_array_t seen = {0};
    aparse__completion_emit_context_t emit_context = {0};

    aparse_error_t completion_rc = APARSE_ERR_OK;
    size_t frame_count = 0;
    size_t option_length = 0;
    bool value_pending = false;
    bool success = true;

    if(!result)
    {
        return;
    }

    if(!config)
    {
        config = &aparse_default_config;
    }

    completion = &result->completion;

    if(completion->current_word >= completion->words.size)
    {
        APARSE__DEBUG(
                "completion ignored: current word index %zu is outside %zu words",
                completion->current_word,
                completion->words.size);
        return;
    }

    current_word = aparse_array_get(
            &completion->words,
            const char *,
            completion->current_word);

    if(!current_word)
    {
        return;
    }

    APARSE__DEBUG(
            "completing word %zu '%s' (%zu words)",
            completion->current_word,
            current_word,
            completion->words.size);

    emit_context.file = stdout;
    emit_context.prefix = current_word;
    emit_context.seen = &seen;
    emit_context.config = config;

    /*
     * Reconstruct active parser frames in dry-run mode. Parse only words before
     * the completion target: the current word is a prefix, not an argument
     * already entered. Including it can incorrectly unwind from a child scope.
     */
    persistent.argc = completion->current_word;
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

    APARSE__DEBUG(
            "completion context: %s, user_error=%d, active_frames=%zu",
            aparse_strerror(completion_rc),
            (int)completion_result.user_error,
            completion_result.stack_frame_count);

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
     * Handle `--option=value` before ordinary word completion. The text before
     * delim must identify an actual option in an active scope.
     */
    equal = strchr(current_word, config->option_delim);
    if(equal)
    {
        option_length = (size_t)(equal - current_word);

        if(aparse__completion_find_builtin(
                    config,
                    current_word,
                    option_length) ==
                APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
        {
            emit_context.prefix = equal + 1;
            emit_context.output_prefix = current_word;
            emit_context.output_prefix_length = option_length + 1;

            if(!aparse__completion_emit_values(
                        &emit_context,
                        completion_shells,
                        sizeof(completion_shells) /
                            sizeof(completion_shells[0])))
            {
                APARSE__ERROR(
                        "aparse",
                        "failed to write completion values");
            }

            goto cleanup;
        }

        value_arg = aparse__completion_find_option(
                &completion_result,
                current_word,
                option_length);

        if(value_arg)
        {
            if(!aparse__completion_invoke(
                        value_arg,
                        equal + 1,
                        current_word,
                        option_length + 1,
                        &seen,
                        config))
            {
                APARSE__ERROR("aparse", "completion callback failed");
            }

            goto cleanup;
        }

    }

    value_pending = aparse__completion_value_is_pending(
            &completion_result);

    /*
     * Built-in actions use the same completion mechanism as user arguments,
     * but their available values are defined internally.
     */
    if(value_pending &&
       aparse__arg_is_builtin(completion_result.arg))
    {
        if(completion_result.builtin_action ==
                APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
        {
            if(!aparse__completion_emit_values(
                        &emit_context,
                        completion_shells,
                        sizeof(completion_shells) /
                            sizeof(completion_shells[0])))
            {
                APARSE__ERROR(
                        "aparse",
                        "failed to write completion values");
            }
        }

        goto cleanup;
    }

    /*
     * A pending value belongs to the failed argument. A missing positional
     * identifies the positional argument that should receive the next word.
     */
    if(value_pending ||
       completion_result.user_error == APARSE_UERR_MISSING_POSITIONAL)
    {
        value_arg = completion_result.arg;

        /*
         * Required positional arguments are recorded in missing_args rather
         * than result->arg. Use the first missing positional as the current
         * completion target when no option/value error supplied an argument.
         */
        if(!value_arg &&
           completion_result.user_error == APARSE_UERR_MISSING_POSITIONAL)
        {
            for(size_t i = 0; i < completion_result.missing_args.size; i++)
            {
                const aparse_argument_t *missing_arg =
                    aparse_array_get(
                            &completion_result.missing_args,
                            const aparse_argument_t *,
                            i);

                if(missing_arg &&
                   missing_arg->kind == APARSE_ARGUMENT_POSITIONAL)
                {
                    value_arg = missing_arg;
                    break;
                }
            }
        }

        if(value_arg && value_arg->completion_fn)
        {
            APARSE__DEBUG("invoking value completion callback for '%s'", current_word);

            if(!aparse__completion_invoke(
                        value_arg,
                        current_word,
                        NULL,
                        0,
                        &seen,
                        config))
            {
                APARSE__ERROR("aparse", "completion callback failed");
            }
        }
    }

    /* Built-in action options are available alongside user-defined options. */
    for(size_t i = 0; i < APARSE_BUILTIN_ACTION_COUNT; i++)
    {
        action = &config->builtin_actions[i];

        if(!aparse__completion_emit_candidate(
                    &emit_context,
                    action->shortopt) ||
           !aparse__completion_emit_candidate(
                    &emit_context,
                    action->longopt))
        {
            APARSE__ERROR(
                    "aparse",
                    "failed to write completion candidate");

            goto cleanup;
        }
    }

    frame_count = APARSE__MIN(
            completion_result.stack_frame_count,
            APARSE_MAX_DEPTH);

    APARSE__DEBUG(
            "emitting options from %zu active frame(s), deepest first",
            frame_count);

    /*
     * Emit the innermost scope first, then walk toward the root. Extension
     * arguments are expanded recursively because they are transparent scopes.
     */
    for(size_t i = frame_count; success && i > 0; i--)
    {
        frame = &completion_result.stack[i - 1];
        success = aparse__completion_emit_arguments(
                &emit_context,
                frame->args,
                frame->args_count);
    }

    if(!success)
    {
        APARSE__ERROR(
                "aparse",
                "failed to write completion candidate");

        goto cleanup;
    }

    /*
     * A missing SUBPARSERS argument identifies the command selector. Its
     * children are subcommands rather than ordinary option definitions.
     */
    {
        const aparse_argument_t *subparsers = NULL;

        if(completion_result.user_error == APARSE_UERR_UNKNOWN_COMMAND)
        {
            subparsers = completion_result.arg;

        }
        else if(completion_result.missing_args.size > 0)
        {
            subparsers = aparse_array_get(
                    &completion_result.missing_args,
                    const aparse_argument_t *,
                    0);
        }

        if(subparsers && subparsers->kind == APARSE_ARGUMENT_SUBPARSERS)
        {
            for(size_t i = 0; i < subparsers->children_count; i++)
            {
                subparser = &subparsers->children[i];

                if(subparser->kind != APARSE_ARGUMENT_SUBPARSER)
                {
                    continue;
                }

                if(!aparse__completion_emit_candidate(
                            &emit_context,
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
    aparse_destroy_array(&seen, config);
    aparse_destroy_result(&completion_result, config);

}

void aparse__destroy_completion(
        aparse_completion_t *completion,
        const aparse_config_t *config)
{
    if(!completion)
        return;

    aparse_destroy_array(&completion->words, config);
    *completion = (aparse_completion_t){0};
}
