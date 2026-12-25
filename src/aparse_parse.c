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

#include <assert.h>
#include <limits.h>
#include <string.h>

#include "aparse_internal.h"
#include "aparse_argument.h"
#include "aparse_output.h"
#include "aparse_scope.h"
#include "aparse_array.h"
#include "aparse_values.h"
#include "aparse_completion_priv.h"

/* ========================================================================= */
/* MARK: Argument helpers                                                    */
/* ========================================================================= */

static const aparse_argument_t *aparse__find_subcommand(
        const aparse_argument_t *subparsers,
        const char *name)
{
    if(!subparsers || !subparsers->children || !name)
        return NULL;

    for(size_t i = 0; i < subparsers->children_count; i++)
    {
        const aparse_argument_t *child = &subparsers->children[i];

        if(child->longopt && strcmp(name, child->longopt) == 0)
            return child;
    }

    return NULL;
}

/* ========================================================================= */
/* MARK: Argument matching                                                   */
/* ========================================================================= */

typedef struct aparse__matched_argument_t
{
    size_t idx;
    const aparse_argument_t *arg;
} aparse__matched_argument_t;

static APARSE__INLINE bool aparse__name_matches(
        const char *name,
        const char *carg,
        const bool allow_equal,
        const aparse_config_t *config)
{
    size_t len = 0;

    if(!name || !carg)
        return false;

    len = strlen(name);
    if(len == 0 || strncmp(name, carg, len) != 0)
        return false;

    return carg[len] == '\0' || (allow_equal && carg[len] == config->option_delim);
}

static APARSE__INLINE bool aparse__match_arg_single(
        const char *shortopt,
        const char *longopt,
        const char *carg,
        const bool allow_equal,
        const aparse_config_t *config)
{
    return aparse__name_matches(shortopt, carg, allow_equal, config) ||
           aparse__name_matches(longopt, carg, allow_equal, config);
}

static aparse__matched_argument_t aparse__match_arg_impl(
        aparse__scope_t *scope,
        const aparse_argument_t *args,
        size_t args_count,
        const char *carg,
        size_t *idx,
        const aparse_config_t *config,
        aparse__matched_argument_t *out_matched)
{
    aparse__matched_argument_t matched = { SIZE_MAX, NULL };

    assert(scope);
    assert(idx);
    assert(out_matched);
    assert(carg);

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];
        size_t arg_idx = 0;

        if(aparse__arg_is_extension(arg))
        {
            matched = aparse__match_arg_impl(
                    scope, arg->children, arg->children_count,
                    carg, idx, config, out_matched);

            if(matched.idx != SIZE_MAX)
                return matched;

            continue;
        }

        assert(*idx != SIZE_MAX);
        arg_idx = (*idx)++;

        if(aparse__arg_is_positional(arg))
        {
            assert(scope->states != NULL);

            if(out_matched->idx == SIZE_MAX &&
               scope->states[arg_idx].processed_count == 0)
            {
                out_matched->idx = arg_idx;
                out_matched->arg = arg;
            }

            continue;
        }

        if(aparse__match_arg_single(
                arg->shortopt, arg->longopt, carg,
                arg->kind == APARSE_ARGUMENT_OPTION,
                config))
        {
            matched.idx = arg_idx;
            matched.arg = arg;
            return matched;
        }
    }

    return matched;
}

static aparse__matched_argument_t aparse__match_arg(
        aparse__scope_t *scope,
        const char *carg,
        const aparse_config_t *config)
{
    size_t idx = 0;
    aparse__matched_argument_t matched = { SIZE_MAX, NULL };
    aparse__matched_argument_t positional = { SIZE_MAX, NULL };

    assert(scope);
    assert(carg);
    assert(config);

    for(size_t i = 0; i < APARSE_BUILTIN_ACTION_COUNT; i++)
    {
        const aparse_builtin_action_t *builtin = &config->builtin_actions[i];

        if(aparse__match_arg_single(
                builtin->shortopt,
                builtin->longopt,
                carg,
                i == APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT,
                config))
        {
            matched.arg = APARSE__ARG((uintptr_t)i);
            return matched;
        }
    }

    matched = aparse__match_arg_impl(
            scope, scope->args, scope->args_count,
            carg, &idx, config, &positional);

    return matched.idx != SIZE_MAX ? matched : positional;
}

/* ========================================================================= */
/* MARK: Option processing                                                   */
/* ========================================================================= */

static APARSE__INLINE size_t aparse__estimate_elem_size(
        const aparse_argument_t *arg)
{
    assert(arg);

    if((arg->type == APARSE_TYPE_STRING ||
            arg->type == APARSE_TYPE_UTF16_STRING) &&
            arg->size == APARSE_STRING_UNBOUNDED)
        return arg->type == APARSE_TYPE_STRING ?
            sizeof(const char *) : sizeof(const uint16_t *);

    if(arg->type == APARSE_TYPE_UTF16_STRING)
        return arg->size <= SIZE_MAX / sizeof(uint16_t) ?
            arg->size * sizeof(uint16_t) : 0;

    return arg->size;
}

static aparse_error_t aparse__process_multi(
        const aparse__matched_argument_t *matched_arg,
        const char *carg,
        aparse__scope_t *scope,
        aparse__persistent_state_t *persistent,
        aparse_result_t *result)
{
    const aparse_argument_t *arg = NULL;
    aparse__argument_state_t *state = NULL;
    const char *value = NULL;
    size_t nargs_mode = 0;
    size_t nargs_count = 0;
    size_t available = 0;
    size_t count = 0;
    size_t elem_size = 0;
    size_t required_capacity = 0;
    size_t value_idx = 0;
    size_t token_idx = 0;
    void *array_ptr = NULL;
    aparse_array_t *out_arr = NULL;
    aparse_argument_t arg_copy = {0};
    aparse_error_t err = APARSE_ERR_OK;

    assert(matched_arg);
    assert(carg);
    assert(scope);
    assert(persistent);
    assert(persistent->config);
    assert(result);

    arg = matched_arg->arg;

    if(!arg)
        return APARSE_ERR_INVALID_DESTINATION;

    if(!arg->out_val &&
            persistent->parse_mode != APARSE__PARSE_MODE_DRY_RUN)
        return APARSE_ERR_INVALID_DESTINATION;

    if(arg->action < 0 || arg->action >= APARSE_ACTION_COUNT)
        return APARSE_ERR_INVALID_SPEC;

    nargs_mode = APARSE_NARGS_MODE(arg->nargs);
    nargs_count = APARSE_NARGS_COUNT(arg->nargs);

    /* Extract an inline option value, if present. */
    value = carg;

    if(arg->kind == APARSE_ARGUMENT_OPTION)
    {
        value = strchr(carg, persistent->config->option_delim);
        if(value)
            value++;
    }

    available = value != NULL;
    value_idx = persistent->current_idx;
    token_idx = persistent->current_idx - 1;

    /* Collect argv values until cardinality is satisfied or parsing stops. */
    while(persistent->current_idx < persistent->argc)
    {
        const char *next_value = persistent->argv[persistent->current_idx];
        aparse__matched_argument_t next = {0};

        if(!next_value)
            break;

        if(nargs_mode == APARSE_NARGS_NONE && available)
            break;

        if((nargs_mode == APARSE_NARGS_EXACT ||
                nargs_mode == APARSE_NARGS_MAXIMUM) &&
                available >= nargs_count)
            break;

        if(nargs_mode == APARSE_NARGS_UNTIL)
        {
            if(arg->terminator &&
                    strcmp(next_value, arg->terminator) == 0)
            {
                persistent->current_idx++;
                break;
            }
        }
        else
        {
            next = aparse__match_arg(
                    scope, next_value, persistent->config);

            if(next.arg && !aparse__arg_is_positional(next.arg))
                break;
        }

        available++;
        persistent->current_idx++;
    }

    switch(nargs_mode)
    {
        case APARSE_NARGS_NONE:
            result->expected_count = 1;

            if(!available)
                return aparse__value_error(
                        result, arg, NULL, APARSE_UERR_MISSING_VALUE);

            count = 1;
            break;

        case APARSE_NARGS_EXACT:
            if(!nargs_count)
                return APARSE_ERR_INVALID_SPEC;

            result->expected_count = nargs_count;

            if(available < nargs_count)
                return aparse__value_error(
                        result, arg, NULL, APARSE_UERR_MISSING_VALUE);

            count = nargs_count;
            break;

        case APARSE_NARGS_MINIMUM:
            result->expected_count = nargs_count;

            if(available < nargs_count)
                return aparse__value_error(
                        result, arg, NULL, APARSE_UERR_MISSING_VALUE);

            count = available;
            break;

        case APARSE_NARGS_MAXIMUM:
            count = available < nargs_count ? available : nargs_count;
            break;

        case APARSE_NARGS_UNTIL:
            result->expected_count = nargs_count;

            if(available < nargs_count)
                return aparse__value_error(
                        result, arg, NULL, APARSE_UERR_MISSING_VALUE);

            count = available;
            break;

        default:
            return APARSE_ERR_INVALID_SPEC;
    }

    /* Builtin actions have no scope slot. */
    state = matched_arg->idx != SIZE_MAX ?
            &scope->states[matched_arg->idx] : NULL;

    assert(state || count == 1);

    if(arg->action == APARSE_ACTION_STORE && state)
        state->item_idx = 0;

    if(!count)
        return APARSE_ERR_OK;

    /* Dry runs simulate destination indexing without writing values. */
    if(persistent->parse_mode == APARSE__PARSE_MODE_DRY_RUN)
    {
        if(state)
        {
            if(state->item_idx > SIZE_MAX - count)
                return APARSE_ERR_SIZE_OVERFLOW;

            state->item_idx += count;
        }

        return APARSE_ERR_OK;
    }

    elem_size = aparse__estimate_elem_size(arg);
    if(elem_size == 0)
        return APARSE_ERR_SIZE_OVERFLOW;

    if(aparse__arg_is_array(arg))
    {
        assert(state);
        out_arr = arg->out_val;

        if(state->item_idx > SIZE_MAX - count)
            return APARSE_ERR_SIZE_OVERFLOW;

        required_capacity = state->item_idx + count;
        err = aparse__array_reserve(
                out_arr, elem_size, required_capacity, persistent->config);

        if(err != APARSE_ERR_OK)
            return err;

        array_ptr = out_arr->data;
    }
    else
        array_ptr = arg->out_val;

    if(!array_ptr)
        return APARSE_ERR_INVALID_DESTINATION;

    arg_copy = *arg;

    if(value)
    {
        arg_copy.out_val =
            (uint8_t *)array_ptr + elem_size * (state ? state->item_idx++ : 0);

        err = aparse__process_primitive(
                &arg_copy, value, persistent, token_idx, result);

        if(err != APARSE_ERR_OK)
        {
            if(result->arg == &arg_copy)
                result->arg = arg;

            return err;
        }

        count--;
    }

    while(count)
    {
        if(value_idx >= persistent->argc || !persistent->argv[value_idx])
            return APARSE_ERR_INTERNAL;

        arg_copy.out_val =
            (uint8_t *)array_ptr + elem_size * (state ? state->item_idx++ : 0);

        err = aparse__process_primitive(
                &arg_copy, persistent->argv[value_idx], persistent,
                value_idx, result);
        value_idx++;

        if(err != APARSE_ERR_OK)
        {
            if(result->arg == &arg_copy)
                result->arg = arg;

            return err;
        }

        count--;
    }

    return APARSE_ERR_OK;
}

/* Append a child by value and return its address for recursive parsing. */
static aparse_error_t aparse__append_subcommand(
        aparse_subcommand_node_t *parent,
        const aparse_argument_t *subcmd,
        const aparse_config_t *config,
        aparse_subcommand_node_t **out_node)
{
    aparse_subcommand_node_t child = {0};
    aparse_subcommand_node_t *children = NULL;
    aparse_error_t rc = APARSE_ERR_OK;

    assert(parent);
    assert(subcmd);
    assert(config);
    assert(out_node);

    *out_node = NULL;
    child.command = subcmd;
    rc = aparse__array_append(
            &parent->children, sizeof(child), &child, config);

    if(rc != APARSE_ERR_OK)
        return rc;

    children = parent->children.data;
    assert(children != NULL);
    assert(parent->children.size > 0);

    *out_node = &children[parent->children.size - 1];
    return APARSE_ERR_OK;
}

/* ========================================================================= */
/* MARK: Parser core                                                         */
/* ========================================================================= */

/* Return the minimum number of values required by a positional argument. */
static aparse_error_t aparse__positional_minimum(
        const aparse_argument_t *arg,
        size_t *minimum)
{
    size_t nargs_count = 0;

    assert(arg);
    assert(minimum);

    *minimum = 0;
    nargs_count = APARSE_NARGS_COUNT(arg->nargs);

    switch(APARSE_NARGS_MODE(arg->nargs))
    {
        case APARSE_NARGS_NONE:
            *minimum = 1;
            break;

        case APARSE_NARGS_EXACT:
            if(!nargs_count)
                return APARSE_ERR_INVALID_SPEC;

            *minimum = nargs_count;
            break;

        case APARSE_NARGS_MINIMUM:
        case APARSE_NARGS_UNTIL:
            *minimum = nargs_count;
            break;

        case APARSE_NARGS_MAXIMUM:
            break;

        default:
            return APARSE_ERR_INVALID_SPEC;
    }

    return APARSE_ERR_OK;
}

/* Report every required positional/subcommand that was never provided. */
static aparse_error_t aparse__check_required_impl(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse__scope_t *scope,
        const aparse_config_t *config,
        aparse_result_t *result,
        size_t *index,
        bool *missing)
{
    assert(scope);
    assert(config);
    assert(result);
    assert(index);
    assert(missing);

    if(!args && args_count)
        return APARSE_ERR_INVALID_SPEC;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];
        aparse_error_t rc = APARSE_ERR_OK;
        size_t state_idx = 0;
        size_t minimum = 0;

        if(aparse__arg_is_extension(arg))
        {
            rc = aparse__check_required_impl(
                    arg->children, arg->children_count,
                    scope, config, result, index, missing);

            if(rc != APARSE_ERR_OK)
                return rc;

            continue;
        }

        assert(*index != SIZE_MAX);
        state_idx = (*index)++;
        assert(scope->states != NULL);

        if(scope->states[state_idx].processed_count > 0)
            continue;

        if(arg->kind == APARSE_ARGUMENT_POSITIONAL)
        {
            rc = aparse__positional_minimum(arg, &minimum);

            if(rc != APARSE_ERR_OK)
                return rc;

            /* Defaults and zero-minimum positionals are optional. */
            if(arg->default_val || minimum == 0)
                continue;
        }
        else if(arg->kind != APARSE_ARGUMENT_SUBPARSERS)
            continue;

        *missing = true;
        result->user_error = APARSE_UERR_MISSING_POSITIONAL;

        rc = aparse__array_append(
                &result->missing_args, sizeof(aparse_argument_t *),
                &arg, config);

        if(rc != APARSE_ERR_OK)
        {
            APARSE__ERROR(
                    "aparse",
                    "failed to add missing positional argument to result: %s",
                    aparse_strerror(rc));
            return rc;
        }
    }

    return APARSE_ERR_OK;
}

static aparse_error_t aparse__check_required(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse__scope_t *scope,
        const aparse_config_t *config,
        aparse_result_t *result)
{
    size_t index = 0;
    bool missing = false;
    aparse_error_t rc = APARSE_ERR_OK;

    assert(scope);
    assert(config);
    assert(result);

    rc = aparse__check_required_impl(
            args, args_count, scope, config, result, &index, &missing);

    if(rc != APARSE_ERR_OK)
        return rc;

    return missing ? APARSE_ERR_USER : APARSE_ERR_OK;
}

static void aparse__replace_stack_frames_impl(
        aparse_stack_frame_t *frames,
        const size_t frame_count,
        const aparse_argument_t *src_args,
        const size_t src_args_count,
        const aparse_argument_t *target_args,
        const size_t target_args_count,
        size_t *current_idx)
{
    if(!frames || !current_idx || *current_idx >= frame_count ||
            (!src_args && src_args_count) ||
            (!target_args && target_args_count) ||
            src_args_count != target_args_count)
        return;

    if(frames[*current_idx].args == src_args)
    {
        frames[*current_idx].args = target_args;
        frames[*current_idx].args_count = target_args_count;
        (*current_idx)++;
    }

    if(*current_idx >= frame_count)
        return;

    /* Follow nested argument arrays in declaration order. */
    for(size_t i = 0; i < src_args_count; i++)
    {
        if(!aparse__arg_contain_subargs(&src_args[i]) ||
                !aparse__arg_contain_subargs(&target_args[i]) ||
                src_args[i].children_count != target_args[i].children_count)
            continue;

        aparse__replace_stack_frames_impl(
                frames, frame_count,
                src_args[i].children, src_args[i].children_count,
                target_args[i].children, target_args[i].children_count,
                current_idx);

        if(*current_idx >= frame_count)
            return;
    }
}

static void aparse__replace_stack_frames(
        aparse_stack_frame_t *frames,
        const size_t frame_count,
        const aparse_argument_t *src_args,
        const size_t src_args_count,
        const aparse_argument_t *target_args,
        const size_t target_args_count)
{
    size_t current_idx = 0;

    if(!frames || frame_count == 0 || src_args_count != target_args_count)
        return;

    aparse__replace_stack_frames_impl(
            frames, frame_count,
            src_args, src_args_count,
            target_args, target_args_count,
            &current_idx);
}

static void aparse__result_remap(
        aparse_result_t *result,
        const aparse_argument_t *src_args,
        const size_t src_args_count,
        const aparse_argument_t *target_args,
        const size_t target_args_count)
{
    const aparse_argument_t *src_frame_args = NULL;
    const aparse_argument_t *target_frame_args = NULL;
    const aparse_argument_t *target_arg = NULL;
    size_t last_frame_idx = 0;
    size_t src_frame_args_count = 0;

    if(!result || (!src_args && src_args_count) ||
            (!target_args && target_args_count) ||
            src_args_count != target_args_count)
        return;

    for(size_t i = 0; i < result->missing_args.size; i++)
    {
        const aparse_argument_t *src_missing_arg =
            ((const aparse_argument_t **)result->missing_args.data)[i];
        const aparse_argument_t *target_missing_arg =
            aparse__arg_find_corresponding(
                    src_args, src_args_count,
                    target_args, target_args_count,
                    src_missing_arg);

        if(target_missing_arg)
        {
            ((const aparse_argument_t **)result->missing_args.data)[i] =
                target_missing_arg;
        }
    }

    if(result->stack_frame_count == 0)
        return;

    last_frame_idx = result->stack_frame_count - 1;
    src_frame_args = result->stack[last_frame_idx].args;
    src_frame_args_count = result->stack[last_frame_idx].args_count;

    aparse__replace_stack_frames(
            result->stack, result->stack_frame_count,
            src_args, src_args_count,
            target_args, target_args_count);

    if(!result->arg || !src_frame_args)
        return;

    target_frame_args = result->stack[last_frame_idx].args;
    target_arg = aparse__arg_find_corresponding(
            src_frame_args, src_frame_args_count,
            target_frame_args,
            result->stack[last_frame_idx].args_count,
            result->arg);

    if(target_arg)
        result->arg = target_arg;
}

static const char *aparse__cmdline_remap_token(
        const aparse_cmdline_t *source,
        char *const *destination,
        const char *token)
{
    size_t i = 0;

    if(!source || !destination || !token)
        return token;

    for(i = 0; i < source->tok_count; i++)
    {
        if(token == source->tok[i])
            return destination[i];
    }

    return token;
}

static void aparse__completion_remap_tokens(
        aparse_completion_t *completion,
        const aparse_cmdline_t *source,
        char *const *destination)
{
    const char **words = NULL;
    size_t i = 0;

    if(!completion || !source || !destination)
        return;

    completion->command_line = aparse__cmdline_remap_token(
            source, destination, completion->command_line);
    completion->word_breaks = aparse__cmdline_remap_token(
            source, destination, completion->word_breaks);

    words = completion->words.data;
    for(i = 0; words && i < completion->words.size; i++)
    {
        words[i] = aparse__cmdline_remap_token(
                source, destination, words[i]);
    }
}

static const aparse_argument_t aparse__bash_completion_args_template[] =
{
    {
        .kind = APARSE_ARGUMENT_POSITIONAL,
        .type = APARSE_TYPE_UINT,
        .metavar = "BASH_CWORD",
        .help = "zero-based index of the current word"
    },
    {
        .kind = APARSE_ARGUMENT_POSITIONAL,
        .type = APARSE_TYPE_UINT,
        .metavar = "BASH_POINT",
        .help = "cursor position within the command line"
    },
    {
        .kind = APARSE_ARGUMENT_POSITIONAL,
        .type = APARSE_TYPE_STRING,
        .metavar = "BASH_LINE",
        .help = "full command line being completed"
    },
    {
        .kind = APARSE_ARGUMENT_POSITIONAL,
        .type = APARSE_TYPE_STRING,
        .metavar = "BASH_WORDBREAKS",
        .help = "characters used to split words during completion"
    },
    {
        .kind = APARSE_ARGUMENT_POSITIONAL,
        .type = APARSE_TYPE_STRING,
        .nargs = APARSE_NARGS(APARSE_NARGS_MINIMUM, 0),
        .metavar = "BASH_WORDS",
        .help = "command-line words as parsed by Bash"
    }
};

/* PowerShell supplies the full command token list. Its current word is last. */
static const aparse_argument_t aparse__pwsh_completion_args_template[] =
{
    {
        .kind = APARSE_ARGUMENT_POSITIONAL,
        .nargs = APARSE_NARGS(APARSE_NARGS_MINIMUM, 0),
        .metavar = "PWSH_WORDS",
        .help = "command-line arguments as parsed by PowerShell"
    }
};

static const aparse_argument_t aparse__shell_completion_args_template[] =
{
    APARSE_EZ_SUBPARSER(
            "bash",
            "shell completion for Bash",
            aparse__bash_completion_args_template),
    APARSE_EZ_SUBPARSER(
            "powershell",
            "shell completion for PowerShell",
            aparse__pwsh_completion_args_template)
};

static const aparse_argument_t aparse__completion_args_template[] =
{
    APARSE_EZ_SUBPARSERS(
            "shell",
            aparse__shell_completion_args_template)
};

static aparse_argument_t *aparse__construct_completion_args(
        aparse_result_t *result,
        aparse_config_t *config)
{
    aparse_argument_t *completion_args = NULL;
    aparse_argument_t *ptr = NULL;

    assert(result);
    assert(config);

    completion_args = aparse__args_deep_copy(
            aparse__completion_args_template,
            APARSE__ARRSZ(aparse__completion_args_template),
            config);

    if(!completion_args)
    {
        APARSE__ERROR("aparse", "failed to allocate completion arguments");
        return NULL;
    }

    ptr = (aparse_argument_t *)(uintptr_t)aparse__arg_find_by_name(
            completion_args,
            APARSE__ARRSZ(aparse__completion_args_template),
            "BASH_CWORD");
    assert(ptr != NULL);
    if(!ptr)
        goto invalid_template;
    ptr->out_val = &result->completion.current_word;
    ptr->size = sizeof(result->completion.current_word);

    ptr = (aparse_argument_t *)(uintptr_t)aparse__arg_find_by_name(
            completion_args,
            APARSE__ARRSZ(aparse__completion_args_template),
            "BASH_POINT");
    assert(ptr != NULL);
    if(!ptr)
        goto invalid_template;
    ptr->out_val = &result->completion.current_position;
    ptr->size = sizeof(result->completion.current_position);

    ptr = (aparse_argument_t *)(uintptr_t)aparse__arg_find_by_name(
            completion_args,
            APARSE__ARRSZ(aparse__completion_args_template),
            "BASH_LINE");
    assert(ptr != NULL);
    if(!ptr)
        goto invalid_template;
    ptr->out_val = &result->completion.command_line;
    ptr->size = APARSE_STRING_UNBOUNDED;

    ptr = (aparse_argument_t *)(uintptr_t)aparse__arg_find_by_name(
            completion_args,
            APARSE__ARRSZ(aparse__completion_args_template),
            "BASH_WORDBREAKS");
    assert(ptr != NULL);
    if(!ptr)
        goto invalid_template;
    ptr->out_val = &result->completion.word_breaks;
    ptr->size = APARSE_STRING_UNBOUNDED;

    ptr = (aparse_argument_t *)(uintptr_t)aparse__arg_find_by_name(
            completion_args,
            APARSE__ARRSZ(aparse__completion_args_template),
            "BASH_WORDS");
    assert(ptr != NULL);
    if(!ptr)
        goto invalid_template;
    ptr->out_val = &result->completion.words;
    ptr->size = APARSE_STRING_UNBOUNDED;

    ptr = (aparse_argument_t *)(uintptr_t)aparse__arg_find_by_name(
            completion_args,
            APARSE__ARRSZ(aparse__completion_args_template),
            "PWSH_WORDS");
    assert(ptr != NULL);
    if(!ptr)
        goto invalid_template;
    ptr->out_val = &result->completion.words;
    ptr->size = APARSE_STRING_UNBOUNDED;

    return completion_args;

invalid_template:
    APARSE__ERROR("aparse", "completion argument template is incomplete");

    aparse__args_deep_free(
            &completion_args,
            APARSE__ARRSZ(aparse__completion_args_template),
            config);

    return NULL;
}

static void aparse__process_completion_request(
        const aparse__persistent_state_t *persistent,
        aparse_result_t *result)
{
    aparse_result_t completion_result = {0};
    aparse_config_t completion_config = {0};
    aparse_error_t parse_rc = APARSE_ERR_OK;
    aparse_argument_t *completion_args = NULL;

    assert(persistent);
    assert(persistent->config);
    assert(result);

    completion_config = *persistent->config;
    memset(completion_config.builtin_actions, 0,
            sizeof(completion_config.builtin_actions));
    completion_config.builtin_actions[APARSE_BUILTIN_ACTION_HELP] =
        aparse_default_config.builtin_actions[APARSE_BUILTIN_ACTION_HELP];

    completion_args = aparse__construct_completion_args(
            result, &completion_config);

    if(!completion_args)
        goto cleanup;

    completion_config.start_idx = (int)persistent->current_idx;
    parse_rc = aparse_parse_from_argv(
            (int)persistent->argc,
            persistent->argv,
            completion_args,
            APARSE__ARRSZ(aparse__completion_args_template),
            &completion_config,
            &completion_result);

    if(parse_rc != APARSE_ERR_OK)
    {
        aparse__result_remap(
                &completion_result,
                completion_args,
                APARSE__ARRSZ(aparse__completion_args_template),
                aparse__completion_args_template,
                APARSE__ARRSZ(aparse__completion_args_template));

        aparse__destroy_completion(&result->completion, &completion_config);
        aparse__free(persistent->config, result->cmdline.tok);
        aparse__free(persistent->config, result->cmdline.utf16_toks);
        *result = completion_result;
        memset(&completion_result, 0, sizeof(completion_result));
    }

    if(parse_rc == APARSE_ERR_OK &&
       completion_result.subcommand_root.children.size == 1)
    {
        const aparse_subcommand_node_t *shell_node =
            &aparse_array_get(
                    &completion_result.subcommand_root.children,
                    aparse_subcommand_node_t,
                    0);

        if(shell_node && shell_node->command && shell_node->command->longopt)
        {
            if(strcmp(shell_node->command->longopt, "bash") == 0)
            {
                result->completion.shell = APARSE_COMPLETION_BASH;
            }
            else if(strcmp(shell_node->command->longopt, "powershell") == 0)
            {
                result->completion.shell = APARSE_COMPLETION_POWERSHELL;
                result->completion.current_word =
                    result->completion.words.size > 0 ?
                    result->completion.words.size - 1 : 0;
            }
        }
    }

    aparse__completion_remap_tokens(
            &result->completion,
            &completion_result.cmdline,
            persistent->argv);

cleanup:
    if(completion_args)
    {
        aparse__args_deep_free(
                &completion_args,
                APARSE__ARRSZ(aparse__completion_args_template),
                &completion_config);
    }

    aparse_destroy_result(&completion_result, &completion_config);
}

aparse_error_t aparse__parse_recursive(
        const aparse_argument_t *args,
        const size_t args_count,
        aparse_subcommand_node_t *node,
        aparse__persistent_state_t *persistent,
        aparse_result_t *result)
{
    aparse_error_t rc = APARSE_ERR_OK;
    aparse__scope_t scope = {0};

    assert(node);
    assert(persistent);
    assert(persistent->config);
    assert(result);

    if(persistent->depth >= APARSE_MAX_DEPTH)
        return APARSE_ERR_TOO_DEEP;

    rc = aparse__scope_create(args, args_count, persistent->config, &scope);
    if(rc != APARSE_ERR_OK)
        return rc;

    persistent->stack[persistent->depth] = (aparse_stack_frame_t){
        .args = args,
        .args_count = args_count
    };
    result->stack[persistent->depth] = persistent->stack[persistent->depth];
    result->stack_frame_count = persistent->depth + 1;
    persistent->depth++;

    while(persistent->current_idx < persistent->argc)
    {
        const char *carg = NULL;
        aparse__matched_argument_t matched_arg = {0};
        const aparse_argument_t *arg = NULL;

        if(result->stack_frame_count > persistent->depth)
        {
            APARSE__DEBUG(
                    "discarding inactive parser frames: %zu -> %zu",
                    result->stack_frame_count,
                    persistent->depth);
            result->stack_frame_count = persistent->depth;
        }

        carg = persistent->argv[persistent->current_idx++];

        if(!carg)
            continue;

        matched_arg = aparse__match_arg(&scope, carg, persistent->config);
        arg = matched_arg.arg;

        if(!arg)
        {
            if(persistent->depth > 1)
            {
                APARSE__DEBUG(
                        "argument '%s' not handled at depth %zu; retrying in parent",
                        carg, persistent->depth);
                persistent->current_idx--;
                break;
            }

            rc = APARSE_ERR_USER;
            result->user_error = APARSE_UERR_UNEXPECTED_ARGUMENT;
            result->unexpected_args =
                &persistent->argv[persistent->current_idx - 1];
            result->unexpected_args_count =
                persistent->argc - persistent->current_idx + 1;
            break;
        }

        if(aparse__arg_is_builtin(arg))
        {
            const aparse_stack_frame_t *top =
                &persistent->stack[persistent->depth - 1];

            result->user_error = APARSE_UERR_BUILTIN_ACTION;
            result->builtin_action =
                (aparse_builtin_action_kind_t)(uintptr_t)arg;

            if(result->builtin_action ==
                    APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
            {
                static aparse_enum_value_t shell_enum_values[
                        APARSE_COMPLETION_COUNT] =
                {
                    [APARSE_COMPLETION_BASH] =
                    {
                        .name = "bash",
                        .value = APARSE_COMPLETION_BASH
                    },
                    [APARSE_COMPLETION_POWERSHELL] = 
                    {
                        .name = "powershell",
                        .value = APARSE_COMPLETION_POWERSHELL
                    }
                };
                static aparse_enum_t shell_enum =
                {
                    .values = shell_enum_values,
                    .count = APARSE__ARRSZ(shell_enum_values),
                    .verify_errmsg = "unsupported shell completion mode"
                };
                aparse_argument_t completion_args = {0};
                const char *completion_name = NULL;
                intmax_t completion_value = 0;

                completion_args.shortopt =
                    persistent->config->builtin_actions[
                        result->builtin_action].shortopt;
                completion_args.longopt =
                    persistent->config->builtin_actions[
                        result->builtin_action].longopt;
                completion_args.kind = APARSE_ARGUMENT_OPTION;
                completion_args.type = APARSE_TYPE_STRING;
                completion_args.size = APARSE_STRING_UNBOUNDED;
                completion_args.out_val = &completion_name;
                completion_args.verify_fn = aparse_verify_enum;
                completion_args.userdata = &shell_enum;
                matched_arg.arg = &completion_args;

                rc = aparse__process_multi(
                        &matched_arg, carg, &scope, persistent, result);

                if(rc != APARSE_ERR_OK)
                {
                    if(result->arg == &completion_args)
                        result->arg = APARSE__ARG(result->builtin_action);
                    break;
                }

                aparse_enum_name_to_value(
                        &shell_enum, completion_name, &completion_value);
                result->completion.shell =
                    (aparse_completion_shell_t)completion_value;
            }
            else if(result->builtin_action == APARSE_BUILTIN_ACTION_COMPLETION)
                aparse__process_completion_request(persistent, result);
            else
            {
                result->arg = top->args;
                result->arg_count = top->args_count;
            }

            rc = APARSE_ERR_USER;
            break;
        }

        assert(matched_arg.idx != SIZE_MAX);
        assert(scope.states != NULL);

        switch(arg->kind)
        {
            case APARSE_ARGUMENT_POSITIONAL:
                rc = aparse__process_multi(
                        &matched_arg, carg, &scope, persistent, result);

                if(rc == APARSE_ERR_OK)
                    scope.states[matched_arg.idx].processed_count = 1;
                break;

            case APARSE_ARGUMENT_FLAG:
                if(persistent->parse_mode != APARSE__PARSE_MODE_DRY_RUN)
                {
                    if(!arg->out_val)
                    {
                        rc = APARSE_ERR_INVALID_DESTINATION;
                        break;
                    }

                    switch(arg->action)
                    {
                        case APARSE_ACTION_STORE_TRUE:
                            *(bool *)arg->out_val = true;
                            break;

                        case APARSE_ACTION_STORE_FALSE:
                            *(bool *)arg->out_val = false;
                            break;

                        case APARSE_ACTION_COUNT:
                            rc = aparse__increment_integer(arg);
                            break;

                        default:
                            rc = APARSE_ERR_INVALID_SPEC;
                            break;
                    }
                }

                if(rc == APARSE_ERR_OK)
                    scope.states[matched_arg.idx].processed_count++;
                break;

            case APARSE_ARGUMENT_OPTION:
                rc = aparse__process_multi(
                        &matched_arg, carg, &scope, persistent, result);

                if(rc == APARSE_ERR_OK)
                    scope.states[matched_arg.idx].processed_count++;
                break;

            case APARSE_ARGUMENT_SUBPARSERS:
            {
                const aparse_argument_t *subcmd =
                    aparse__find_subcommand(arg, carg);
                aparse_subcommand_node_t *child_node = NULL;

                if(!subcmd)
                {
                    rc = aparse__value_error(
                            result, arg, carg, APARSE_UERR_UNKNOWN_COMMAND);
                    break;
                }

                rc = aparse__append_subcommand(
                        &result->subcommand_root, subcmd,
                        persistent->config, &child_node);
                if(rc != APARSE_ERR_OK)
                    break;

                assert(child_node != NULL);
                rc = aparse__parse_recursive(
                        subcmd->children, subcmd->children_count,
                        child_node, persistent, result);
                if(rc != APARSE_ERR_OK)
                    break;

                scope.states[matched_arg.idx].processed_count = 1;
                break;
            }

            default:
                rc = APARSE_ERR_INVALID_SPEC;
                break;
        }

        if(rc != APARSE_ERR_OK)
        {
            if(result->stack_frame_count == 0)
            {
                memcpy(result->stack, persistent->stack,
                        sizeof(result->stack[0]) * persistent->depth);
                result->stack_frame_count = persistent->depth;
            }

            break;
        }
    }

    if(rc == APARSE_ERR_OK)
    {
        rc = aparse__check_required(
                args, args_count, &scope, persistent->config, result);
    }

    if(rc == APARSE_ERR_OK)
        aparse__scope_finalize(args, args_count, &scope);

    aparse__scope_destroy(&scope, persistent->config);
    assert(persistent->depth > 0);
    persistent->depth--;
    return rc;
}

/* ========================================================================= */
/* MARK: Parsing API                                                         */
/* ========================================================================= */

/* Build owned UTF-8 and UTF-16 token views. Each pointer array and its
 * contiguous token data share one allocation, so each view needs one free. */
static aparse_error_t aparse__cmdline_create(
        char *const *argv,
        const size_t argc,
        const aparse_config_t *config,
        aparse_cmdline_t *cmdline)
{
    size_t utf8_size = 0;
    size_t utf16_size = 0;
    size_t utf8_offset = 0;
    size_t utf16_offset = 0;
    size_t utf16_ptr_size = 0;
    size_t utf16_data_offset = 0;
    size_t i = 0;
    void *utf16_data = NULL;
    aparse_error_t rc = APARSE_ERR_OK;

    if(!argv || !argc || !config || !cmdline ||
            argc > SIZE_MAX / sizeof(*cmdline->tok) ||
            argc > SIZE_MAX / sizeof(*cmdline->utf16_toks))
        return APARSE_ERR_INVALID_ARGUMENT;

    memset(cmdline, 0, sizeof(*cmdline));

    for(i = 0; i < argc; i++)
    {
        size_t len = 0;
        size_t units = 0;

        if(!argv[i])
            return APARSE_ERR_INVALID_ARGUMENT;

        len = strlen(argv[i]);
        if(len == SIZE_MAX || utf8_size > SIZE_MAX - len - 1)
            return APARSE_ERR_SIZE_OVERFLOW;
        utf8_size += len + 1;

        rc = aparse_convert_utf8_to_utf16(
                (const uint8_t *)argv[i], len, NULL, 0, &units,
                APARSE_CONVERSION_STRICT);
        if(rc != APARSE_ERR_OK)
            return rc;

        if(units == SIZE_MAX || utf16_size > SIZE_MAX - units - 1)
            return APARSE_ERR_SIZE_OVERFLOW;
        utf16_size += units + 1;
    }

    utf16_ptr_size = argc * sizeof(*cmdline->utf16_toks);
    utf16_data_offset = utf16_ptr_size;

    if(utf16_data_offset % _Alignof(uint16_t))
    {
        size_t padding = _Alignof(uint16_t) -
            utf16_data_offset % _Alignof(uint16_t);

        if(utf16_data_offset > SIZE_MAX - padding)
            return APARSE_ERR_SIZE_OVERFLOW;

        utf16_data_offset += padding;
    }

    if(utf8_size > SIZE_MAX - argc * sizeof(*cmdline->tok) ||
            utf16_size > (SIZE_MAX - utf16_data_offset) / sizeof(uint16_t))
        return APARSE_ERR_SIZE_OVERFLOW;

    cmdline->tok = aparse__malloc(
            config, argc * sizeof(*cmdline->tok) + utf8_size);
    if(!cmdline->tok)
        return APARSE_ERR_OUT_OF_MEMORY;

    cmdline->utf16_toks = aparse__malloc(
            config, utf16_data_offset + utf16_size * sizeof(uint16_t));
    if(!cmdline->utf16_toks)
    {
        aparse__free(config, cmdline->tok);
        memset(cmdline, 0, sizeof(*cmdline));
        return APARSE_ERR_OUT_OF_MEMORY;
    }

    utf16_data = (uint8_t *)cmdline->utf16_toks + utf16_data_offset;

    for(i = 0; i < argc; i++)
    {
        size_t len = strlen(argv[i]);
        size_t units = 0;

        cmdline->tok[i] = (char *)cmdline->tok +
            argc * sizeof(*cmdline->tok) + utf8_offset;
        memcpy(cmdline->tok[i], argv[i], len + 1);
        utf8_offset += len + 1;

        cmdline->utf16_toks[i] = (uint16_t *)utf16_data + utf16_offset;

        rc = aparse_convert_utf8_to_utf16(
                (const uint8_t *)argv[i], len,
                cmdline->utf16_toks[i], utf16_size - utf16_offset,
                &units, APARSE_CONVERSION_STRICT);
        if(rc != APARSE_ERR_OK)
            goto error;

        cmdline->utf16_toks[i][units] = 0;
        utf16_offset += units + 1;
    }

    cmdline->tok_count = argc;
    return APARSE_ERR_OK;

error:
    aparse__free(config, cmdline->tok);
    aparse__free(config, cmdline->utf16_toks);
    memset(cmdline, 0, sizeof(*cmdline));
    return rc;
}

aparse_error_t aparse_parse_from_argv(
        const int argc,
        char *const *argv,
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config,
        aparse_result_t *result)
{
    aparse__persistent_state_t persistent = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    if(argc <= 0 || !argv || (!args && args_count > 0) ||
            !aparse__config_is_valid(config) || !result)
        return APARSE_ERR_INVALID_ARGUMENT;

    memset(result, 0, sizeof(*result));
    rc = aparse__cmdline_create(argv, (size_t)argc, config, &result->cmdline);
    if(rc != APARSE_ERR_OK)
        return rc;

    persistent.argc = (size_t)argc;
    persistent.argv = result->cmdline.tok;
    persistent.utf16_argv = result->cmdline.utf16_toks;
    persistent.config = config;
    persistent.parse_mode = APARSE__PARSE_MODE_NORMAL;
    persistent.current_idx = (size_t)config->start_idx;
    result->program = result->cmdline.tok[0];

    rc = aparse__parse_recursive(
            args, args_count, &result->subcommand_root,
            &persistent, result);
    return rc;
}

void aparse__parse_win32_cmdline(
        const char *cmdline,
        char **argv,
        char *args,
        size_t *out_argc,
        size_t *out_charc)
{
    const char *p = cmdline;
    char c = '\0';
    bool copy_character = false;
    bool in_quotes = false;
    size_t numslash = 0;

    assert(cmdline);
    assert(out_argc);
    assert(out_charc);
    assert(!argv || args);

    *out_charc = 0;
    *out_argc = 1;

    /* Parse the program name. */
    if(argv != NULL)
        *argv++ = args;

    do
    {
        if(*p == '"')
        {
            in_quotes = !in_quotes;
            c = *p++;
            continue;
        }

        ++*out_charc;

        if(args != NULL)
            *args++ = *p;

        c = *p++;

    } while(c != '\0' && (in_quotes || (c != ' ' && c != '\t')));

    if(c == '\0')
        --p;
    else if(args != NULL)
        *(args - 1) = '\0';

    in_quotes = false;

    /* Parse remaining arguments. */
    for(;;)
    {
        if(*p != '\0')
        {
            while(*p == ' ' || *p == '\t')
                ++p;
        }

        if(*p == '\0')
            break;

        if(argv != NULL)
            *argv++ = args;

        ++*out_argc;

        for(;;)
        {
            copy_character = true;
            numslash = 0;

            while(*p == '\\')
            {
                ++p;
                ++numslash;
            }

            if(*p == '"')
            {
                if(numslash % 2u == 0)
                {
                    if(in_quotes && p[1] == '"')
                        ++p;
                    else
                    {
                        copy_character = false;
                        in_quotes = !in_quotes;
                    }
                }

                numslash /= 2u;
            }

            while(numslash > 0)
            {
                if(args != NULL)
                    *args++ = '\\';

                ++*out_charc;
                --numslash;
            }

            if(*p == '\0' || (!in_quotes && (*p == ' ' || *p == '\t')))
                break;

            if(copy_character)
            {
                if(args != NULL)
                    *args++ = *p;

                ++*out_charc;
            }

            ++p;
        }

        if(args != NULL)
            *args++ = '\0';

        ++*out_charc;
    }
}

aparse_error_t aparse_parse_from_win32_cmdline(
        const char *cmdline,
        const size_t cmdline_len,
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config,
        aparse_result_t *result)
{
    aparse_error_t rc = APARSE_ERR_OK;
    char *cmdline_copy = NULL;
    char **argv = NULL;
    char *token_storage = NULL;
    size_t argument_count = 0;
    size_t character_count = 0;
    size_t parsed_argument_count = 0;
    size_t parsed_character_count = 0;

    if(!cmdline || (!args && args_count > 0) ||
            !aparse__config_is_valid(config) || !result)
        return APARSE_ERR_INVALID_ARGUMENT;

    memset(result, 0, sizeof(*result));

    if(cmdline_len == SIZE_MAX)
        return APARSE_ERR_SIZE_OVERFLOW;

    cmdline_copy = aparse__malloc(config, cmdline_len + 1);
    if(!cmdline_copy)
        return APARSE_ERR_OUT_OF_MEMORY;

    memcpy(cmdline_copy, cmdline, cmdline_len);
    cmdline_copy[cmdline_len] = '\0';

    aparse__parse_win32_cmdline(
            cmdline_copy, NULL, NULL,
            &argument_count, &character_count);

    if(argument_count > (size_t)INT_MAX ||
            argument_count > SIZE_MAX / sizeof(*argv))
    {
        rc = APARSE_ERR_SIZE_OVERFLOW;
        goto cleanup;
    }

    argv = aparse__malloc(config, argument_count * sizeof(*argv));
    if(!argv)
    {
        rc = APARSE_ERR_OUT_OF_MEMORY;
        goto cleanup;
    }

    token_storage = aparse__malloc(config, character_count);
    if(!token_storage)
    {
        rc = APARSE_ERR_OUT_OF_MEMORY;
        goto cleanup;
    }

    aparse__parse_win32_cmdline(
            cmdline_copy, argv, token_storage,
            &parsed_argument_count, &parsed_character_count);

    assert(parsed_argument_count == argument_count);
    assert(parsed_character_count == character_count);

    if(parsed_argument_count != argument_count ||
            parsed_character_count != character_count)
    {
        rc = APARSE_ERR_INTERNAL;
        goto cleanup;
    }

    rc = aparse_parse_from_argv(
            (int)argument_count, argv, args, args_count, config, result);
cleanup:
    aparse__free(config, token_storage);
    aparse__free(config, argv);
    aparse__free(config, cmdline_copy);
    return rc;
}
