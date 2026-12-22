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

#include "aparse_internal.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32) && !defined(__CYGWIN__)
#    include <windows.h>
#    include <io.h>
#else
#    include <unistd.h>
#    include <sys/ioctl.h>
#endif

/* ========================================================================= */
/* MARK: Program name                                                        */
/* ========================================================================= */

void aparse_get_program_name(
        char *out_buf,
        const size_t size)
{
    if(!out_buf || size == 0)
        return;

    snprintf(out_buf, size, "%s", "unknown");

#if defined(_WIN32) && !defined(__CYGWIN__)
    {
        char path[MAX_PATH] = {0};
        DWORD len = 0;
        const char *name = NULL;

        len = GetModuleFileNameA(NULL, path, MAX_PATH);
        if(len == 0 || len >= MAX_PATH)
            return;

        name = strrchr(path, '\\');
        if(!name)
            name = strrchr(path, '/');

        snprintf(out_buf, size, "%s", name ? name + 1 : path);
    }
#elif defined(__linux__)
    {
        char path[PATH_MAX] = {0};
        ssize_t len = 0;
        const char *name = NULL;

        len = readlink("/proc/self/exe", path, sizeof(path) - 1);
        if(len <= 0 || (size_t)len >= sizeof(path) - 1)
            return;

        path[(size_t)len] = '\0';

        name = strrchr(path, '/');
        snprintf(out_buf, size, "%s", name ? name + 1 : path);
    }
#endif
}

/* ========================================================================= */
/* MARK: Argument helpers                                                    */
/* ========================================================================= */

/* A small integer-valued arg pointer identifies a built-in action. */
static APARSE__INLINE bool aparse__result_arg_is_builtin(
        const aparse_result_t *result)
{
    uintptr_t value = 0;

    if(!result || !result->arg)
        return false;

    value = (uintptr_t)result->arg;
    return value > 0 && value <= (uintptr_t)APARSE_BUILTIN_ACTION_COUNT;
}

static APARSE__INLINE const char *aparse__result_arg_display_name(
        const aparse_result_t *result,
        const aparse_config_t *config)
{
    const char *name = NULL;
    if(!result)
        return "";

    if(aparse__result_arg_is_builtin(result))
    {
        const aparse_builtin_action_t *action = 
            &config->builtin_actions[(uintptr_t)result->arg];
        name = action->longopt ? action->longopt : 
            (action->shortopt ? action->shortopt : 
             (action->metavar ? action->metavar : ""));
    } else {
        const aparse_argument_t *arg = result->arg;
        name = arg->longopt ? arg->longopt : 
            (arg->shortopt ? arg->shortopt : 
             (arg->metavar ? arg->metavar : ""));
    }

    return APARSE__NULL_TO_EMPTY(name);
}

/* Flags and options are the only arguments with option spellings. */
static APARSE__INLINE bool aparse__arg_is_optional(
        const aparse_argument_t *arg)
{
    return arg &&
        (arg->kind == APARSE_ARGUMENT_FLAG ||
         arg->kind == APARSE_ARGUMENT_OPTION);
}

/* Find a child command belonging to the supplied SUBPARSERS scope. */
static const aparse_argument_t *aparse__find_subcommand_by_scope(
        const aparse_argument_t *subparsers,
        const aparse_argument_t *scope_args)
{
    if(!subparsers ||
       subparsers->kind != APARSE_ARGUMENT_SUBPARSERS ||
       !subparsers->children)
        return NULL;

    for(size_t i = 0; i < subparsers->children_count; i++)
    {
        if(subparsers->children[i].children == scope_args)
            return &subparsers->children[i];
    }

    return NULL;
}

/* ========================================================================= */
/* MARK: Output primitives                                                   */
/* ========================================================================= */

/*
 * Output helpers accept a FILE pointer. Passing NULL disables output while
 * preserving the returned visible width. This keeps measurement and printing
 * on the same formatting path.
 *
 * ANSI escape sequences are deliberately excluded from visible widths.
 */

static int aparse__puts(
        FILE *file,
        const char *str)
{
    int len = 0;

    if(!str)
        return 0;

    len = (int)strlen(str);

    if(file)
        fputs(str, file);

    return len;
}

static void aparse__set_color(
        FILE *file,
        const char *color)
{
    if(file)
        fputs(APARSE__ANSI_ESCAPE(color), file);
}

static int aparse__put_colored(
        FILE *file,
        const char *color,
        const char *str)
{
    int len = 0;

    aparse__set_color(file, color);
    len = aparse__puts(file, str);
    aparse__set_color(file, APARSE__COLOR_DEFAULT);

    return len;
}

static int aparse__pad(
        FILE *file,
        const int count)
{
    if(count <= 0)
        return 0;

    if(file)
        fprintf(file, "%*s", count, "");

    return count;
}

/* ========================================================================= */
/* MARK: Terminal width                                                      */
/* ========================================================================= */

static int aparse__get_terminal_width(void)
{
    /* COLUMNS takes precedence, which is useful for redirected output and tests. */
    {
        const char *env = getenv("COLUMNS");
        if(env && *env)
        {
            char *end = NULL;
            unsigned long width = 0;

            errno = 0;
            width = strtoul(env, &end, 10);

            if(errno == 0 &&
               end != env &&
               *end == '\0' &&
               width > 0 &&
               width <= INT_MAX)
                return (int)width;
        }
    }

#if defined(_WIN32) && !defined(__CYGWIN__)
    {
        int fd = 0;

        fd = _fileno(APARSE__STREAM);
        if(fd >= 0)
        {
            intptr_t os_handle = -1;

            os_handle = _get_osfhandle(fd);
            if(os_handle != -1)
            {
                CONSOLE_SCREEN_BUFFER_INFO info = {0};

                if(GetConsoleScreenBufferInfo((HANDLE)os_handle, &info))
                {
                    int width = 0;

                    width = info.srWindow.Right -
                        info.srWindow.Left + 1;

                    if(width > 0)
                        return width;
                }
            }
        }
    }
#else
    {
        struct winsize info = {0};
        int fd = 0;

        fd = fileno(APARSE__STREAM);
        if(fd >= 0 &&
           ioctl(fd, TIOCGWINSZ, &info) == 0 &&
           info.ws_col > 0)
            return (int)info.ws_col;
    }
#endif

    return 80;
}

/* ========================================================================= */
/* MARK: Text wrapping                                                       */
/* ========================================================================= */

/*
 * Wrap text at whitespace while preserving explicit newlines.
 *
 * start_col is the indentation used for continuation lines. A word wider than
 * the available width is kept intact rather than split.
 */
static void aparse__print_wrapped(
        FILE *file,
        const char *text,
        const int start_col,
        const int term_width)
{
    const char *p = text;
    size_t col = 0;
    size_t usable_width = 0;

    if(!p || !file)
        return;

    if(term_width > start_col)
        usable_width = (size_t)(term_width - start_col);

    while(*p)
    {
        const char *word_start = NULL;
        size_t word_len = 0;

        if(*p == '\n')
        {
            fputc('\n', file);
            aparse__pad(file, start_col);

            col = 0;
            p++;
            continue;
        }

        /* Discard whitespace between words, but leave newlines for the
         * explicit-newline handling above. */
        while(*p && *p != '\n' && isspace((unsigned char)*p))
            p++;

        if(!*p)
            break;

        if(*p == '\n')
            continue;

        word_start = p;

        while(*p && !isspace((unsigned char)*p))
        {
            p++;
            word_len++;
        }

        if(col > 0 &&
           (word_len >= usable_width ||
            col + 1 > usable_width - word_len))
        {
            fputc('\n', file);
            aparse__pad(file, start_col);
            col = 0;
        }

        if(col > 0)
        {
            fputc(' ', file);
            col++;
        }

        fwrite(word_start, 1, word_len, file);
        col += word_len;
    }
}

/* ========================================================================= */
/* MARK: Argument type formatting                                            */
/* ========================================================================= */

static APARSE__INLINE const char *aparse__infer_metavar(
        const aparse_argument_t *arg)
{
    if(!arg)
        return "UNKNOWN";

    switch(arg->type)
    {
        case APARSE_TYPE_STRING:
            return "STRING";

        case APARSE_TYPE_INT:
            return "INT";

        case APARSE_TYPE_UINT:
            return "UINT";

        case APARSE_TYPE_FLOAT:
            return "FLOAT";

        case APARSE_TYPE_DOUBLE:
            return "DOUBLE";

        default:
            return "UNKNOWN";
    }
}

static APARSE__INLINE const char *aparse__arg_type_string(
        const aparse_argument_t *arg)
{
    if(!arg)
        return "value";

    switch(arg->type)
    {
        case APARSE_TYPE_STRING:
            return "string";

        case APARSE_TYPE_INT:
            return "integer";

        case APARSE_TYPE_UINT:
            return "unsigned integer";

        case APARSE_TYPE_FLOAT:
            return "floating-point number";

        case APARSE_TYPE_DOUBLE:
            return "double-precision floating-point number";

        default:
            return "unknown";
    }
}

/* Copying avoids alignment and effective-type assumptions about default_val. */
#define APARSE__PRINT_DEFAULT_AS(file_, type_, format_) \
    do \
    { \
        type_ value = 0; \
        memcpy(&value, arg->default_val, sizeof(value)); \
        fprintf(file_, format_, value); \
    } \
    while(0)

static void aparse__print_default(
        FILE *file,
        const aparse_argument_t *arg)
{
    if(!file || !arg || !arg->default_val)
        return;

    switch(arg->type)
    {
        case APARSE_TYPE_STRING:
        {
            const char *str = NULL;

            if(arg->size == APARSE_STRING_UNBOUNDED)
                memcpy(&str, arg->default_val, sizeof(str));
            else
                str = (const char *)arg->default_val;

            fputs(str ? str : "(null)", file);
            break;
        }

        case APARSE_TYPE_INT:
            switch(arg->size)
            {
                case 1:
                    APARSE__PRINT_DEFAULT_AS(file, int8_t, "%" PRId8);
                    break;

                case 2:
                    APARSE__PRINT_DEFAULT_AS(file, int16_t, "%" PRId16);
                    break;

                case 4:
                    APARSE__PRINT_DEFAULT_AS(file, int32_t, "%" PRId32);
                    break;

                case 8:
                    APARSE__PRINT_DEFAULT_AS(file, int64_t, "%" PRId64);
                    break;

                default:
                    fputs("<unknown>", file);
                    break;
            }
            break;

        case APARSE_TYPE_UINT:
            switch(arg->size)
            {
                case 1:
                    APARSE__PRINT_DEFAULT_AS(file, uint8_t, "%" PRIu8);
                    break;

                case 2:
                    APARSE__PRINT_DEFAULT_AS(file, uint16_t, "%" PRIu16);
                    break;

                case 4:
                    APARSE__PRINT_DEFAULT_AS(file, uint32_t, "%" PRIu32);
                    break;

                case 8:
                    APARSE__PRINT_DEFAULT_AS(file, uint64_t, "%" PRIu64);
                    break;

                default:
                    fputs("<unknown>", file);
                    break;
            }
            break;

        case APARSE_TYPE_FLOAT:
        {
            float value = 0.0f;

            memcpy(&value, arg->default_val, sizeof(value));
            fprintf(file, "%.9g", (double)value);
            break;
        }

        case APARSE_TYPE_DOUBLE:
            APARSE__PRINT_DEFAULT_AS(file, double, "%.17g");
            break;

        default:
            fputs("<unknown>", file);
            break;
    }
}

#undef APARSE__PRINT_DEFAULT_AS

static APARSE__INLINE bool aparse__has_printable_default(
        const aparse_argument_t *arg)
{
    return arg &&
        arg->default_val &&
        (arg->kind == APARSE_ARGUMENT_POSITIONAL ||
         arg->kind == APARSE_ARGUMENT_OPTION) &&
        !aparse__arg_is_array(arg);
}

/* ========================================================================= */
/* MARK: Usage output                                                        */
/* ========================================================================= */

/* Return the visible representation of one usage argument. */
static int aparse__usage_part(
        FILE *file,
        const aparse_argument_t *arg)
{
    int len = 0;

    if(!arg)
        return 0;

    if(aparse__arg_is_optional(arg))
    {
        bool is_option = false;
        const char *name = NULL;

        is_option = arg->kind == APARSE_ARGUMENT_OPTION;

        name = is_option ?
            (arg->longopt ? arg->longopt : arg->shortopt) :
            (arg->shortopt ? arg->shortopt : arg->longopt);

        len += aparse__puts(file, "[");
        aparse__set_color(file, APARSE__COLOR_CYAN);
        len += aparse__puts(file, APARSE__NULL_TO_EMPTY(name));

        if(is_option)
        {
            len += aparse__puts(file, " ");
            aparse__set_color(file, APARSE__COLOR_YELLOW);
            len += aparse__puts(
                    file,
                    arg->metavar ?
                        arg->metavar :
                        aparse__infer_metavar(arg));
        }

        aparse__set_color(file, APARSE__COLOR_DEFAULT);
        len += aparse__puts(file, "]");
    }
    else if(arg->kind == APARSE_ARGUMENT_POSITIONAL)
    {
        len += aparse__put_colored(
                file,
                APARSE__COLOR_GREEN,
                APARSE__NULL_TO_EMPTY(aparse__positional_name(arg)));
    }
    else if(arg->kind == APARSE_ARGUMENT_SUBPARSERS)
    {
        if(arg->metavar)
        {
            aparse__set_color(file, APARSE__COLOR_GREEN);
            len += aparse__puts(file, arg->metavar);
            len += aparse__puts(file, " ...");
            aparse__set_color(file, APARSE__COLOR_DEFAULT);
        }
        else if(arg->children && arg->children_count)
        {
            len += aparse__puts(file, "{");

            for(size_t i = 0; i < arg->children_count; i++)
            {
                if(i > 0)
                    len += aparse__puts(file, ", ");

                len += aparse__puts(
                        file,
                        APARSE__NULL_TO_EMPTY(arg->children[i].longopt));
            }

            len += aparse__puts(file, "} ...");
        }
    }

    return len;
}

/* Print one usage argument, starting a continuation line when necessary. */
static void aparse__print_usage_part(
        FILE *file,
        const int term_width,
        const int indent,
        const aparse_argument_t *arg,
        int *current_col)
{
    int len = 0;

    if(!file || !arg || !current_col)
        return;

    len = aparse__usage_part(NULL, arg);
    if(len == 0)
        return;

    if(*current_col + 1 + len > term_width)
    {
        fputc('\n', file);
        *current_col = aparse__pad(file, indent);
    }
    else
    {
        *current_col += aparse__puts(file, " ");
    }

    *current_col += aparse__usage_part(file, arg);
}

/* Print positional names and selected subcommands in the active command path. */
static int aparse__print_command_path(
        const aparse_result_t *result)
{
    int len = 0;
    size_t idx = 0;
    size_t frame_count = 0;

    if(!result)
        return 0;

    frame_count = result->stack_frame_count;

    /* The stack is fixed-size even if a malformed result reports otherwise. */
    if(frame_count > APARSE_MAX_DEPTH)
        frame_count = APARSE_MAX_DEPTH;

    while(idx + 1 < frame_count)
    {
        const aparse_argument_t *args = result->stack[idx].args;
        size_t args_count = result->stack[idx].args_count;
        const aparse_argument_t *subcmd = NULL;

        if(!args)
            break;

        for(size_t i = 0; i < args_count && !subcmd; i++)
        {
            if(args[i].kind == APARSE_ARGUMENT_POSITIONAL)
            {
                len += aparse__puts(APARSE__STREAM, " ");
                len += aparse__puts(
                        APARSE__STREAM,
                        APARSE__NULL_TO_EMPTY(
                            aparse__positional_name(&args[i])));
                continue;
            }

            subcmd = aparse__find_subcommand_by_scope(
                    &args[i],
                    result->stack[idx + 1].args);
        }

        if(!subcmd)
            break;

        len += aparse__puts(APARSE__STREAM, " ");
        len += aparse__put_colored(
                APARSE__STREAM,
                APARSE__COLOR_BOLD_MAGENTA,
                APARSE__NULL_TO_EMPTY(subcmd->longopt));

        idx++;
    }

    return len;
}

/* Print either optional arguments or positional/subparser arguments. */
static void aparse__print_usage_group(
        const aparse_result_t *result,
        const bool optional,
        const int term_width,
        const int indent,
        int *current_col)
{
    const aparse_stack_frame_t *frame = NULL;
    if(!result || !current_col)
        return;

    frame = &result->stack[result->stack_frame_count - 1];
    for(size_t i = 0; i < frame->args_count; i++)
    {
        const aparse_argument_t *arg = &frame->args[i];

        if(aparse__arg_is_optional(arg) != optional)
            continue;

        aparse__print_usage_part(
                APARSE__STREAM,
                term_width,
                indent,
                arg,
                current_col);
    }
}

void aparse_print_usage(
        const aparse_result_t *result)
{
    char program_name[APARSE__PROGRAM_NAME_MAX] = {0};
    int term_width = 0;
    int current_col = 0;
    int indent = 0;

    if(!result)
        return;

    aparse_get_program_name(program_name, sizeof(program_name));
    term_width = aparse__get_terminal_width();

    current_col += aparse__put_colored(
            APARSE__STREAM,
            APARSE__COLOR_BOLD_BLUE,
            "usage: ");

    current_col += aparse__put_colored(
            APARSE__STREAM,
            APARSE__COLOR_BOLD_MAGENTA,
            program_name);

    current_col += aparse__print_command_path(result);

    /* Continuation lines align with the first argument, not the usage label. */
    indent = current_col + 1;

    aparse__print_usage_group(
            result, true, term_width, indent, &current_col);

    aparse__print_usage_group(
            result, false, term_width, indent, &current_col);

    fputc('\n', APARSE__STREAM);
}

/* ========================================================================= */
/* MARK: Error output                                                        */
/* ========================================================================= */

void aparse_print_error(
        const aparse_result_t *result,
        const aparse_config_t *config)
{
    char program_name[APARSE__PROGRAM_NAME_MAX] = {0};

    if(!result)
        return;

    aparse_get_program_name(program_name, sizeof(program_name));

    switch(result->user_error)
    {
        case APARSE_UERR_MISSING_VALUE:
            APARSE__ERROR(
                    program_name,
                    "option '%s' expected %zu value%s.",
                    aparse__result_arg_display_name(result, config),
                    result->expected_count,
                    result->expected_count == 1 ? "" : "s");
            break;

        case APARSE_UERR_INVALID_VALUE:
            APARSE__ERROR(
                    program_name,
                    "invalid %s '%s'",
                    aparse__result_arg_is_builtin(result) ?
                        "value" : aparse__arg_type_string(result->arg),
                    APARSE__NULL_TO_EMPTY(result->value));
            break;

        case APARSE_UERR_VALUE_OVERFLOW:
            APARSE__ERROR(
                    program_name,
                    "value '%s' is too large for argument '%s'",
                    APARSE__NULL_TO_EMPTY(result->value),
                    aparse__result_arg_display_name(result, config));
            break;

        case APARSE_UERR_VALUE_UNDERFLOW:
            APARSE__ERROR(
                    program_name,
                    "value '%s' underflows argument '%s'",
                    APARSE__NULL_TO_EMPTY(result->value),
                    aparse__result_arg_display_name(result, config));
            break;

        case APARSE_UERR_VERIFICATION:
            APARSE__ERROR(
                    program_name,
                    "invalid value '%s' for '%s': %s",
                    APARSE__NULL_TO_EMPTY(result->value),
                    aparse__result_arg_display_name(result, config),
                    APARSE__NULL_TO_EMPTY(result->verification_error));
            break;

        case APARSE_UERR_UNKNOWN_COMMAND:
        {
            const aparse_argument_t *children = NULL;
            size_t count = 0;

            if(result->arg)
            {
                children = result->arg->children;
                count = result->arg->children_count;
            }

            aparse__log_prefix(program_name, APARSE__ERROR_LABEL);

            fprintf(
                    APARSE__STREAM,
                    "invalid choice: '%s'",
                    APARSE__NULL_TO_EMPTY(result->value));

            if(children && count > 0)
            {
                fputs(" (choose from ", APARSE__STREAM);

                for(size_t i = 0; i < count; i++)
                {
                    if(i > 0)
                        fputs(", ", APARSE__STREAM);

                    fputs(
                            APARSE__NULL_TO_EMPTY(children[i].longopt),
                            APARSE__STREAM);
                }

                fputc(')', APARSE__STREAM);
            }

            fputc('\n', APARSE__STREAM);
            break;
        }

        case APARSE_UERR_UNEXPECTED_ARGUMENT:
            aparse__log_prefix(program_name, APARSE__ERROR_LABEL);
            fputs("unrecognized argument: ", APARSE__STREAM);
            for(size_t i = 0; i < result->unexpected_args_count; i++)
            {
                if(i > 0)
                    fputs(", ", APARSE__STREAM);

                fputs(APARSE__NULL_TO_EMPTY(result->unexpected_args[i]),
                        APARSE__STREAM);
            }
            fputc('\n', APARSE__STREAM);
            break;

        case APARSE_UERR_MISSING_POSITIONAL:
            aparse__log_prefix(program_name, APARSE__ERROR_LABEL);
            fputs("the following arguments are required: ", APARSE__STREAM);
            for(size_t i = 0; i < result->missing_args.size; i++)
            {
                const aparse_argument_t *arg = NULL;

                if(i > 0)
                    fputs(", ", APARSE__STREAM);

                arg = ((const aparse_argument_t **)result->missing_args.data)[i];
                fputs(
                        APARSE__NULL_TO_EMPTY(aparse__positional_name(arg)),
                        APARSE__STREAM);
            }
            fputc('\n', APARSE__STREAM);
            break;

        default:
            APARSE__ERROR(
                    program_name,
                    "%s",
                    aparse_user_strerror(result->user_error));
            break;
    }
}

/* ========================================================================= */
/* MARK: Help labels                                                         */
/* ========================================================================= */

/* Print an argument label and return its visible width. */
static int aparse__print_argument_label(
        FILE *file,
        const int indent,
        const aparse_argument_t *arg,
        const aparse_config_t *config)
{
    int len = 0;

    if(!arg || !config)
        return 0;

    len += aparse__pad(
            file,
            indent * config->space_per_indent);

    if(aparse__arg_is_optional(arg))
    {
        const char *name = NULL;

        name = arg->shortopt ? arg->shortopt : arg->longopt;

        len += aparse__put_colored(
                file,
                APARSE__COLOR_BOLD_GREEN,
                APARSE__NULL_TO_EMPTY(name));

        if(arg->shortopt && arg->longopt)
        {
            len += aparse__puts(file, ", ");

            len += aparse__put_colored(
                    file,
                    APARSE__COLOR_BOLD_CYAN,
                    arg->longopt);
        }

        if(arg->kind == APARSE_ARGUMENT_OPTION)
        {
            len += aparse__puts(file, " ");

            len += aparse__put_colored(
                    file,
                    APARSE__COLOR_BOLD_YELLOW,
                    arg->metavar ?
                        arg->metavar :
                        aparse__infer_metavar(arg));
        }
    }
    else
    {
        len += aparse__put_colored(
                file,
                APARSE__COLOR_BOLD_GREEN,
                APARSE__NULL_TO_EMPTY(aparse__positional_name(arg)));
    }

    return len;
}

/*
 * Builtin actions have their own definition type. Format them directly rather
 * than casting them to aparse_argument_t, which has a different memory layout.
 */
static int aparse__print_builtin_label(
        FILE *file,
        const int indent,
        const aparse_builtin_action_t *action,
        const aparse_config_t *config)
{
    int len = 0;
    const char *name = NULL;

    if(!action || !config)
        return 0;

    len += aparse__pad(
            file,
            indent * config->space_per_indent);

    name = action->shortopt ? action->shortopt : action->longopt;

    len += aparse__put_colored(
            file,
            APARSE__COLOR_BOLD_GREEN,
            APARSE__NULL_TO_EMPTY(name));

    if(action->shortopt && action->longopt)
    {
        len += aparse__puts(file, ", ");

        len += aparse__put_colored(
                file,
                APARSE__COLOR_BOLD_CYAN,
                action->longopt);
    }

    if(action->metavar)
    {
        len += aparse__puts(file, " ");
        len += aparse__put_colored(
                file,
                APARSE__COLOR_BOLD_YELLOW,
                action->metavar);
    }

    return len;
}

/* ========================================================================= */
/* MARK: Help text                                                           */
/* ========================================================================= */

/*
 * Print the help text in the column following its label.
 *
 * When a label is wider than help_position, its description moves to the next
 * line. Defaults are appended to the description and are only shown for
 * supported scalar arguments.
 */
static void aparse__print_help_text(
        FILE *file,
        const int label_len,
        const int help_position,
        const char *help,
        const aparse_argument_t *arg,
        const int term_width)
{
    if(!file)
        return;

    if(label_len > help_position)
    {
        fputc('\n', file);
        aparse__pad(file, help_position + 1);
    }
    else
    {
        aparse__pad(file, help_position - label_len);
        fputc(' ', file);
    }

    aparse__print_wrapped(
            file,
            APARSE__NULL_TO_EMPTY(help),
            help_position + 1,
            term_width);

    if(aparse__has_printable_default(arg))
    {
        fputs(" (default: ", file);
        aparse__print_default(file, arg);
        fputc(')', file);
    }

    fputc('\n', file);
}

/* ========================================================================= */
/* MARK: Help label width                                                    */
/* ========================================================================= */

/*
 * Calculate the widest argument label in a scope.
 *
 * EXTENSION and GROUP entries are transparent for label-width calculation.
 * Subparser command names are included one level deeper.
 */
static int aparse__help_label_max_width(
        const aparse_argument_t *args,
        const size_t args_count,
        const int depth,
        const bool expand_subparsers,
        const aparse_config_t *config)
{
    int width = 0;

    if(!args || !config)
        return 0;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];

        if(aparse__arg_is_extension(arg))
        {
            int child_width = 0;

            child_width = aparse__help_label_max_width(
                    arg->children,
                    arg->children_count,
                    depth,
                    expand_subparsers,
                    config);

            width = APARSE__MAX(width, child_width);
            continue;
        }

        width = APARSE__MAX(
                width,
                aparse__print_argument_label(
                    NULL,
                    depth,
                    arg,
                    config));

        if(expand_subparsers &&
           arg->kind == APARSE_ARGUMENT_SUBPARSERS &&
           arg->children)
        {
            int child_width = 0;

            child_width = aparse__help_label_max_width(
                    arg->children,
                    arg->children_count,
                    depth + 1,
                    false,
                    config);

            width = APARSE__MAX(width, child_width);
        }
    }

    return width;
}

/*
 * Calculate the shared help label width.
 *
 * Builtin actions and user-defined arguments use the same alignment.
 */
static int aparse__help_label_width(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config)
{
    int width = 0;

    if(!config)
        return 0;

    for(size_t i = 0; i < APARSE_BUILTIN_ACTION_COUNT; i++)
    {
        const aparse_builtin_action_t *action =
            &config->builtin_actions[i];

        if(!action->shortopt && !action->longopt)
            continue;

        width = APARSE__MAX(
                width,
                aparse__print_builtin_label(NULL, 1, action, config));
    }

    width = APARSE__MAX(
            width,
            aparse__help_label_max_width(
                args,
                args_count,
                1,
                true,
                config));

    return APARSE__MIN(width, APARSE__DEFAULT_HELP_POSITION);
}

/* ========================================================================= */
/* MARK: Help group detection                                                */
/* ========================================================================= */

/*
 * Check whether a group contains at least one printable argument.
 *
 * EXTENSION and GROUP entries are transparent containers here. In
 * particular, nested named groups do not introduce additional headings.
 */
static bool aparse__help_group_has_arguments(
        const aparse_argument_t *args,
        const size_t args_count)
{
    if(!args)
        return false;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];

        if(aparse__arg_is_extension(arg))
        {
            if(aparse__help_group_has_arguments(
                        arg->children,
                        arg->children_count))
                return true;

            continue;
        }

        return true;
    }

    return false;
}

/* ========================================================================= */
/* MARK: Positional and subparser help                                       */
/* ========================================================================= */

/*
 * Print positional arguments recursively.
 *
 * EXTENSION entries and unnamed GROUP entries are transparent.
 * Named GROUP entries are handled separately by aparse__print_groups().
 *
 * SUBPARSERS entries expose their command names as positional entries.
 */
static void aparse__print_help_positionals_impl(
        const aparse_argument_t *args,
        const size_t args_count,
        const int label_width,
        const int term_width,
        const int depth,
        const bool include_optional,
        const bool expand_subparsers,
        bool *printed,
        const aparse_config_t *config)
{
    if(!args || !printed || !config)
        return;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];
        int label_len = 0;

        /*
         * Traverse extensions and unnamed groups transparently.
         * Named groups belong to the separate group section.
         */
        if(aparse__arg_is_extension(arg))
        {
            if(arg->kind == APARSE_ARGUMENT_GROUP && arg->group_name)
                continue;

            aparse__print_help_positionals_impl(
                    arg->children,
                    arg->children_count,
                    label_width,
                    term_width,
                    depth,
                    include_optional,
                    expand_subparsers,
                    printed,
                    config);

            continue;
        }

        if(!include_optional && aparse__arg_is_optional(arg))
            continue;

        if(!*printed)
        {
            aparse__put_colored(
                    APARSE__STREAM,
                    APARSE__COLOR_BOLD_BLUE,
                    "positional arguments:");

            fputc('\n', APARSE__STREAM);
            *printed = true;
        }

        label_len = aparse__print_argument_label(
                APARSE__STREAM,
                depth,
                arg,
                config);

        aparse__print_help_text(
                APARSE__STREAM,
                label_len,
                label_width,
                arg->help,
                arg,
                term_width);

        if(expand_subparsers &&
           arg->kind == APARSE_ARGUMENT_SUBPARSERS &&
           arg->children)
        {
            aparse__print_help_positionals_impl(
                    arg->children,
                    arg->children_count,
                    label_width,
                    term_width,
                    depth + 1,
                    true,
                    false,
                    printed,
                    config);
        }
    }
}

/*
 * Print positional help.
 *
 * Optional arguments are excluded because they are displayed separately.
 */
static void aparse__print_help_positionals(
        const aparse_argument_t *args,
        const size_t args_count,
        const int label_width,
        const int term_width,
        const aparse_config_t *config)
{
    bool printed = false;

    aparse__print_help_positionals_impl(
            args,
            args_count,
            label_width,
            term_width,
            1,
            false,
            true,
            &printed,
            config);

    if(printed)
        fputc('\n', APARSE__STREAM);
}

/* ========================================================================= */
/* MARK: Option help                                                         */
/* ========================================================================= */

/*
 * Print optional arguments recursively.
 *
 * EXTENSION entries and unnamed GROUP entries are transparent.
 * Named GROUP entries are handled separately by aparse__print_groups().
 */
static void aparse__print_help_options_impl(
        const aparse_argument_t *args,
        const size_t args_count,
        const int label_width,
        const int term_width,
        bool *printed,
        const aparse_config_t *config)
{
    if(!args || !printed || !config)
        return;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];
        int label_len = 0;

        /*
         * Traverse extensions and unnamed groups transparently.
         * Named groups belong to the separate group section.
         */
        if(aparse__arg_is_extension(arg))
        {
            if(arg->kind == APARSE_ARGUMENT_GROUP && arg->group_name)
                continue;

            aparse__print_help_options_impl(
                    arg->children,
                    arg->children_count,
                    label_width,
                    term_width,
                    printed,
                    config);

            continue;
        }

        if(!aparse__arg_is_optional(arg))
            continue;

        if(!*printed)
        {
            aparse__put_colored(
                    APARSE__STREAM,
                    APARSE__COLOR_BOLD_BLUE,
                    "options:");

            fputc('\n', APARSE__STREAM);
            *printed = true;
        }

        label_len = aparse__print_argument_label(
                APARSE__STREAM,
                1,
                arg,
                config);

        aparse__print_help_text(
                APARSE__STREAM,
                label_len,
                label_width,
                arg->help,
                arg,
                term_width);
    }
}

/*
 * Print builtin actions followed by user-defined options.
 *
 * Hidden builtin actions are excluded.
 */
static void aparse__print_help_options(
        const aparse_argument_t *args,
        const size_t args_count,
        const int label_width,
        const int term_width,
        const aparse_config_t *config)
{
    bool printed = false;

    if(!config)
        return;

    for(size_t i = 0; i < APARSE_BUILTIN_ACTION_COUNT; i++)
    {
        const aparse_builtin_action_t *action =
            &config->builtin_actions[i];
        int label_len = 0;

        if(!action->shortopt && !action->longopt)
            continue;

        if(action->hidden)
            continue;

        if(!printed)
        {
            aparse__put_colored(
                    APARSE__STREAM,
                    APARSE__COLOR_BOLD_BLUE,
                    "options:");

            fputc('\n', APARSE__STREAM);
            printed = true;
        }

        label_len = aparse__print_builtin_label(
                APARSE__STREAM,
                1,
                action,
                config);

        aparse__print_help_text(
                APARSE__STREAM,
                label_len,
                label_width,
                action->help,
                NULL,
                term_width);
    }

    aparse__print_help_options_impl(
            args,
            args_count,
            label_width,
            term_width,
            &printed,
            config);

    if(printed)
        fputc('\n', APARSE__STREAM);
}

/* ========================================================================= */
/* MARK: Named group help                                                    */
/* ========================================================================= */

/*
 * Print every argument inside a named group.
 *
 * Unlike the positional and option printers, this function does not filter
 * by argument type. All arguments are printed.
 *
 * EXTENSION and GROUP entries are transparent. Nested GROUP entries do not
 * introduce additional headings, even when they have a group_name.
 *
 * Subparser command names are also printed one level deeper.
 */
static void aparse__print_help_group_arguments(
        const aparse_argument_t *args,
        const size_t args_count,
        const int label_width,
        const int term_width,
        const int depth,
        const bool expand_subparsers,
        const aparse_config_t *config)
{
    if(!args || !config)
        return;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];
        int label_len = 0;

        /*
         * All containers inside a named group are transparent.
         * Their group_name values are intentionally ignored.
         */
        if(aparse__arg_is_extension(arg))
        {
            aparse__print_help_group_arguments(
                    arg->children,
                    arg->children_count,
                    label_width,
                    term_width,
                    depth,
                    expand_subparsers,
                    config);

            continue;
        }

        label_len = aparse__print_argument_label(
                APARSE__STREAM,
                depth,
                arg,
                config);

        aparse__print_help_text(
                APARSE__STREAM,
                label_len,
                label_width,
                arg->help,
                arg,
                term_width);

        if(expand_subparsers &&
           arg->kind == APARSE_ARGUMENT_SUBPARSERS &&
           arg->children)
        {
            aparse__print_help_group_arguments(
                    arg->children,
                    arg->children_count,
                    label_width,
                    term_width,
                    depth + 1,
                    false,
                    config);
        }
    }
}

/*
 * Find and print named groups.
 *
 * Named groups are printed after the normal positional and options sections.
 * EXTENSION and unnamed GROUP entries are traversed transparently so named
 * groups nested inside them can still be found.
 *
 * Only groups containing at least one printable argument are displayed.
 */
static void aparse__print_groups_impl(
        const aparse_argument_t *args,
        const size_t args_count,
        const int label_width,
        const int term_width,
        bool *printed,
        const aparse_config_t *config)
{
    if(!args || !printed || !config)
        return;

    for(size_t i = 0; i < args_count; i++)
    {
        const aparse_argument_t *arg = &args[i];

        if(!aparse__arg_is_extension(arg))
            continue;

        if(arg->kind == APARSE_ARGUMENT_GROUP && arg->group_name)
        {
            if(!aparse__help_group_has_arguments(
                        arg->children,
                        arg->children_count))
                continue;

            /* Separate groups without leaving a trailing blank line. */
            if(*printed)
                fputc('\n', APARSE__STREAM);

            aparse__put_colored(
                    APARSE__STREAM,
                    APARSE__COLOR_BOLD_BLUE,
                    arg->group_name);

            fputc(':', APARSE__STREAM);
            fputc('\n', APARSE__STREAM);

            aparse__print_help_group_arguments(
                    arg->children,
                    arg->children_count,
                    label_width,
                    term_width,
                    1,
                    true,
                    config);

            *printed = true;
            continue;
        }

        aparse__print_groups_impl(
                arg->children,
                arg->children_count,
                label_width,
                term_width,
                printed,
                config);
    }
}

/*
 * Print all named groups.
 */
static void aparse__print_groups(
        const aparse_argument_t *args,
        const size_t args_count,
        const int label_width,
        const int term_width,
        const aparse_config_t *config)
{
    bool printed = false;

    aparse__print_groups_impl(
            args,
            args_count,
            label_width,
            term_width,
            &printed,
            config);
}

/* ========================================================================= */
/* MARK: Public help output                                                  */
/* ========================================================================= */

/*
 * Print the complete help text for a parsed argument scope.
 *
 * Output order:
 *
 *   1. Positional arguments
 *   2. Builtin and user-defined options
 *   3. Named groups
 *
 * Named groups are handled independently so their headings are never
 * duplicated between the positional and options sections.
 */
void aparse_print_help(
        const aparse_result_t *result,
        const aparse_config_t *config)
{
    int term_width = 0;
    int label_width = 0;

    if(!result || !result->arg)
        return;

    if(!config)
        config = &aparse_default_config;

    term_width = aparse__get_terminal_width();

    label_width = aparse__help_label_width(
            result->arg,
            result->arg_count,
            config);

    aparse__print_help_positionals(
            result->arg,
            result->arg_count,
            label_width,
            term_width,
            config);

    aparse__print_help_options(
            result->arg,
            result->arg_count,
            label_width,
            term_width,
            config);

    aparse__print_groups(
            result->arg,
            result->arg_count,
            label_width,
            term_width,
            config);
}