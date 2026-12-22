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
#include <inttypes.h>
#include <string.h>

#include "aparse_argument.h"
#include "aparse_output.h"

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
/* MARK: Argument default                                                    */
/* ========================================================================= */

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
                        aparse__arg_infer_metavar(arg));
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
 * EXTENSION and GROUP entries are transparent containers. Nested groups
 * do not introduce additional headings.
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
        bool *printed_group,
        const aparse_config_t *config)
{
    if(!args || !printed || !printed_group || !config)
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
                    printed_group,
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

        *printed_group = true;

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
                    printed_group,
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
        bool *printed_group,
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
            printed_group,
            config);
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
        bool *printed_group,
        const aparse_config_t *config)
{
    if(!args || !printed || !printed_group || !config)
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
                    printed_group,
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

        *printed_group = true;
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
        bool *printed_group,
        const aparse_config_t *config)
{
    bool printed = false;

    if(!config || !printed_group)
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
            if(*printed_group)
                fputc('\n', APARSE__STREAM);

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

        *printed_group = true;
    }

    aparse__print_help_options_impl(
            args,
            args_count,
            label_width,
            term_width,
            &printed,
            printed_group,
            config);
}

/* ========================================================================= */
/* MARK: Named group help                                                    */
/* ========================================================================= */

/*
 * Print every argument inside a named group.
 *
 * All argument types are printed. EXTENSION and GROUP entries are
 * transparent, including nested named groups.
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
 * EXTENSION and unnamed GROUP entries are traversed transparently.
 * Empty named groups are skipped.
 */
static void aparse__print_groups_impl(
        const aparse_argument_t *args,
        const size_t args_count,
        const int label_width,
        const int term_width,
        bool *printed,
        bool *printed_group,
        const aparse_config_t *config)
{
    if(!args || !printed || !printed_group || !config)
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

            /*
             * Separate this group from preceding sections or groups.
             */
            if(*printed_group)
                fputc('\n', APARSE__STREAM);

            aparse__set_color(APARSE__STREAM, APARSE__COLOR_BOLD_BLUE);
            fprintf(APARSE__STREAM, "%s:\n", arg->group_name);
            aparse__set_color(APARSE__STREAM, APARSE__COLOR_DEFAULT);

            aparse__print_help_group_arguments(
                    arg->children,
                    arg->children_count,
                    label_width,
                    term_width,
                    1,
                    true,
                    config);

            *printed = true;
            *printed_group = true;
            continue;
        }

        aparse__print_groups_impl(
                arg->children,
                arg->children_count,
                label_width,
                term_width,
                printed,
                printed_group,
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
        bool *printed_group,
        const aparse_config_t *config)
{
    bool printed = false;

    aparse__print_groups_impl(
            args,
            args_count,
            label_width,
            term_width,
            &printed,
            printed_group,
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
 * printed_group tracks whether any content has already been emitted, allowing
 * the three sections to maintain consistent spacing.
 */
void aparse_print_help(
        const aparse_result_t *result,
        const aparse_config_t *config)
{
    int term_width = 0;
    int label_width = 0;
    bool printed_group = false;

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
            &printed_group,
            config);

    aparse__print_help_options(
            result->arg,
            result->arg_count,
            label_width,
            term_width,
            &printed_group,
            config);

    aparse__print_groups(
            result->arg,
            result->arg_count,
            label_width,
            term_width,
            &printed_group,
            config);
}