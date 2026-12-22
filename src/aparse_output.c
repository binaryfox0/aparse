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

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdarg.h>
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

#include "aparse_output.h"
#include "aparse_argument.h"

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
/* MARK: Output primitives                                                   */
/* ========================================================================= */

/*
 * Output helpers accept a FILE pointer. Passing NULL disables output while
 * preserving the returned visible width. This keeps measurement and printing
 * on the same formatting path.
 *
 * ANSI escape sequences are deliberately excluded from visible widths.
 */

int aparse__puts(
        void *file,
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

void aparse__set_color(
        void *file,
        const char *color)
{
    if(file)
        fputs(APARSE__ANSI_ESCAPE(color), file);
}

int aparse__put_colored(
        void *file,
        const char *color,
        const char *str)
{
    int len = 0;

    aparse__set_color(file, color);
    len = aparse__puts(file, str);
    aparse__set_color(file, APARSE__COLOR_DEFAULT);

    return len;
}

int aparse__pad(
        void *file,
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

int aparse__get_terminal_width(void)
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
    }
    else
    {
        const aparse_argument_t *arg = result->arg;

        name = arg->longopt ? arg->longopt :
            (arg->shortopt ? arg->shortopt :
             (arg->metavar ? arg->metavar : ""));
    }

    return APARSE__NULL_TO_EMPTY(name);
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
/* MARK: Argument type formatting                                            */
/* ========================================================================= */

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
                        aparse__arg_infer_metavar(arg));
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

                fputs(
                        APARSE__NULL_TO_EMPTY(result->unexpected_args[i]),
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
/* MARK: Logging                                                             */
/* ========================================================================= */

/* Print the "<source>: <type>: " prefix shared by all diagnostics. */
void aparse__log_prefix(
        const char *source,
        const char *type)
{
    fputs(source ? source : "aparse", APARSE__STREAM);
    fputs(": ", APARSE__STREAM);
    fputs(type ? type : "", APARSE__STREAM);
    fputs(": ", APARSE__STREAM);
}

APARSE__PRINTF(3, 4) void aparse__log(
        const char *source,
        const char *type,
        APARSE__PRINTF_FMT const char *fmt,
        ...)
{
    va_list va;

    if(!fmt)
        return;

    aparse__log_prefix(source, type);

    va_start(va, fmt);
    vfprintf(APARSE__STREAM, fmt, va);
    va_end(va);

    fputc('\n', APARSE__STREAM);
}
