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

#ifndef APARSE_H
#define APARSE_H

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/* =========================================================================
 * Configuration constants and macros
 * ========================================================================= */

#define APARSE_MAX_DEPTH          8
#define APARSE_STRING_UNBOUNDED   0

#define APARSE__NARGS_SHIFT       (sizeof(size_t) * CHAR_BIT - 4)
#define APARSE_NARGS_MODE_MASK    ((size_t)0xF << APARSE__NARGS_SHIFT)

/*
 * APARSE_MAX_DEPTH is the maximum number of active argument scopes, including
 * the root scope.
 * APARSE_STRING_UNBOUNDED (zero) selects pointer storage for strings.
 *
 * Value-count policy for options and positional arguments. Use
 * APARSE_NARGS(mode, count) for modes that take a count. NONE is the plain
 * value zero and consumes one value, not zero values. EXACT and MAXIMUM
 * require a positive count; MINIMUM and UNTIL allow zero.
 */
typedef enum aparse_nargs_mode
{
    /* Consume exactly one value. Flags consume no values regardless of nargs. */
    APARSE_NARGS_NONE    = 0,

    /* Require count values; a short input produces APARSE_UERR_MISSING_VALUE. */
    APARSE_NARGS_EXACT,

    /* Require count values, then consume until a recognized non-positional
     * argument or the end of argv. The destination is an aparse_array_t. */
    APARSE_NARGS_MINIMUM,

    /* Consume at most count values, stopping earlier at a recognized
     * non-positional argument or the end of argv. A short input is allowed. */
    APARSE_NARGS_MAXIMUM,

    /* Consume tokens until one exactly equals terminator, even when a token
     * otherwise matches an option. The terminator is consumed, not stored.
     * Require at least count values. A NULL terminator means consume to argv's
     * end. */
    APARSE_NARGS_UNTIL,

    /* Sentinel; not a valid mode. */
    APARSE_NARGS_COUNT
} aparse_nargs_mode_t;

/* Extract the mode or count from an APARSE_NARGS(...) encoding. */
#define APARSE_NARGS_MODE(n)      \
    (((n) & APARSE_NARGS_MODE_MASK) >> APARSE__NARGS_SHIFT)
#define APARSE_NARGS_COUNT(n)     ((n) & ~APARSE_NARGS_MODE_MASK)

/* Compile-time checks used to keep APARSE_NARGS usable in static initializers. */
#define APARSE__STATIC_ASSERT_EXPR(c) \
    (0 * sizeof(char[(c) ? 1 : -1]))

/* Encode a mode and count in size_t. The mode must be below
 * APARSE_NARGS_COUNT; the count must fit outside the four high mode bits. */
#define APARSE_NARGS(m, v) \
    (APARSE__STATIC_ASSERT_EXPR((m) < APARSE_NARGS_COUNT) + \
     APARSE__STATIC_ASSERT_EXPR((v) <= ~APARSE_NARGS_MODE_MASK) + \
     (((size_t)(m) << APARSE__NARGS_SHIFT) | (size_t)(v)))

/* Create a one-element compound literal, commonly used for default_val.
 * Its lifetime must cover parsing and any later use of the definition. */
#define APARSE_PTR(type, value) (type[1]){(value)}


/* =========================================================================
 * Allocator and dynamic array
 * ========================================================================= */

/* Allocation callbacks. Parsing requires realloc and free; malloc is optional
 * and falls back to realloc(userdata, NULL, size). Callbacks receive userdata.
 * Keep userdata and the allocator valid until all its allocations are freed. */
typedef void *(*aparse_malloc_fn)(void *userdata, size_t size);
typedef void *(*aparse_realloc_fn)(void *userdata, void *ptr, size_t size);
typedef void (*aparse_free_fn)(void *userdata, void *ptr);

typedef struct
{
    aparse_malloc_fn malloc;
    aparse_realloc_fn realloc;
    aparse_free_fn free;
    void *userdata;
} aparse_alloc_t;

#define aparse_array_get(array, type, idx) (((type*)(array)->data)[(idx)])

/* Resizable storage used by APPEND and every non-NONE nargs mode. data holds
 * size elements with capacity slots. Unbounded strings use borrowed const char *
 * elements; other values occupy arg->size bytes per element. */
typedef struct
{
    void *data;
    size_t size;
    size_t capacity;
} aparse_array_t;


/* =========================================================================
 * Argument types, kinds, and actions
 * ========================================================================= */

/* Value conversion/storage type. STRING uses a borrowed const char * when
 * size is APARSE_STRING_UNBOUNDED, otherwise a bounded char buffer.
 * UTF16_STRING uses the corresponding const uint16_t * or uint16_t[] storage;
 * bounded size is measured in UTF-16 code units, including the terminator.
 * INT and UINT use 1, 2, 4, or 8-byte storage; FLOAT and DOUBLE use their
 * C types. BOOL is supported for flags, not as a value-taking primitive. */
typedef enum
{
    APARSE_TYPE_STRING,
    APARSE_TYPE_INT,
    APARSE_TYPE_UINT,
    APARSE_TYPE_FLOAT,
    APARSE_TYPE_DOUBLE,
    APARSE_TYPE_BOOL,
    APARSE_TYPE_UTF16_STRING
} aparse_argument_type_t;

/* Argument role. POSITIONAL takes non-option input; FLAG takes no value;
 * OPTION takes a value; SUBPARSERS selects a child command. SUBPARSER is the
 * kind used for entries in a SUBPARSERS list. EXTENSION inserts definitions
 * into the enclosing scope and has no independent command-line token. */
typedef enum
{
    APARSE_ARGUMENT_POSITIONAL,
    APARSE_ARGUMENT_FLAG,
    APARSE_ARGUMENT_OPTION,
    APARSE_ARGUMENT_SUBPARSER,
    APARSE_ARGUMENT_SUBPARSERS,
    APARSE_ARGUMENT_EXTENSION,
    APARSE_ARGUMENT_HELP,
    APARSE_ARGUMENT_GROUP
} aparse_argument_kind_t;

/* Destination update action. STORE writes a value (or replaces the value for
 * repeated options); APPEND uses an aparse_array_t. COUNT increments an
 * integer destination for each flag occurrence. STORE_TRUE aliases STORE
 * and is handled as true for flags; STORE_FALSE sets a boolean flag false. */
typedef enum
{
    APARSE_ACTION_STORE = 0,
    APARSE_ACTION_APPEND,
    APARSE_ACTION_COUNT,
    /* Same value as STORE; sets a boolean flag to true. */
    APARSE_ACTION_STORE_TRUE = APARSE_ACTION_STORE,
    APARSE_ACTION_STORE_FALSE = 3
} aparse_action_t;


typedef struct
{
    const char *name;
    intmax_t value;
} aparse_enum_value_t;

typedef struct
{
    const aparse_enum_value_t *values;
    size_t count;
    /* error message will be used instead of default, constructed one */
    const char *verify_errmsg;
} aparse_enum_t;

bool aparse_enum_name_to_value(
        const aparse_enum_t *enumeration,
        const char *name,
        intmax_t *out_value);

/* =========================================================================
 * Argument verification
 * ========================================================================= */

typedef struct aparse_argument aparse_argument_t;
typedef bool (*aparse_verify_fn)(
        const aparse_argument_t *arg,
        const void *value,
        char *out_errmsg,
        size_t errmsg_size,
        void *userdata);

bool aparse_verify_enum(
        const aparse_argument_t *arg,
        const void *value,
        char *out_errmsg,
        size_t errmsg_size,
        void *userdata);

/* Completion callbacks emit complete candidate strings through emit_fn.
 * The emitter filters candidates by prefix and handles shell output encoding.
 * For --option=value, prefix contains only the value portion and the emitter
 * restores the option spelling. Callback and emitter userdata are valid only
 * until the completion callback returns; do not retain the emitter. Returning
 * false from either callback signals a generation/write failure. */
typedef bool (*aparse_completion_emit_fn)(
        void *userdata,
        const char *candidate);
typedef bool (*aparse_completion_fn)(
        void *userdata,
        const aparse_argument_t *arg,
        const char *prefix,
        aparse_completion_emit_fn emit_fn,
        void *emit_userdata);

bool aparse_completion_enum(
        void *userdata,
        const aparse_argument_t *arg,
        const char *prefix,
        aparse_completion_emit_fn emit_fn,
        void *emit_userdata);

/* =========================================================================
 * Argument definition
 * ========================================================================= */

/*
 * One argument, flag, option, command entry, or argument-list extension.
 * Definitions and strings referenced by them are borrowed, must remain valid
 * throughout parsing, and are not modified by the parser.
 *
 * Matching is literal: option prefixes are caller supplied, no abbreviation
 * is performed, and options accept NAME=value in either spelling. Configured
 * help/version triggers are matched before user definitions. A SUBPARSERS
 * selector matches a child's longopt.
 *
 * Destination requirements:
 * - A string with size zero writes a borrowed input pointer through
 *   const char **. A nonzero size writes a NUL-terminated char buffer; it must
 *   have room for the complete value and its terminator.
 * - INT/UINT require size 1, 2, 4, or 8. FLOAT and DOUBLE require their
 *   corresponding C type sizes. BOOL is used with flag actions and requires
 *   a bool destination.
 * - APPEND or any nargs mode other than NONE requires an aparse_array_t
 *   destination. Unbounded string elements are borrowed const char * values;
 *   other elements occupy size bytes each.
 *
 * An untouched non-array value with default_val receives it at successful
 * scope finalization. A default also makes a positional optional. Defaults
 * are not applied to SUBPARSERS or array destinations.
 *
 * nargs is encoded with APARSE_NARGS(mode, count); NONE consumes one value.
 * terminator is consulted by UNTIL. verify_fn runs after each converted value
 * and receives a pointer to that value; a non-NULL return becomes the
 * verification diagnostic. completion_fn optionally generates candidate
 * values for this argument. It receives, the argument, the current prefix, 
 * an emitter callback, and emitter userdata. Emit complete candidate strings; 
 * the emitter performs prefix filtering. Return false if generation fails. 
 * children/children_count hold command entries for SUBPARSERS or 
 * inserted definitions for EXTENSION.
 *
 * Destinations are written during parsing and are not rolled back after an
 * error. Array size is published when its scope completes successfully.
 */
struct aparse_argument
{
    aparse_argument_kind_t kind;
    aparse_argument_type_t type;
    aparse_action_t action;

    const char *longopt;
    const char *shortopt;
    const char *help;
    const char *metavar;

    const void *default_val;
    void *out_val;
    size_t size;
    size_t nargs;
    const char *terminator;

    aparse_verify_fn verify_fn;
    void *userdata;
    aparse_completion_fn completion_fn;

    const struct aparse_argument *children;
    size_t children_count;

    const char *group_name;
};


/* =========================================================================
 * EZ API
 * ========================================================================= */

/*
 * Convenience initializers for argument definitions. They can be used in
 * static arrays. The generic OPTION and POSITIONAL forms expose type, action,
 * nargs, destination, and size; use designated initializers for defaults,
 * verification, terminators, or child metadata.
 *
 * EZ string forms store borrowed input pointers through char ** destinations;
 * they do not allocate or copy string storage. For fixed buffers, use a
 * generic form and pass the buffer capacity as size. SUBPARSER, SUBPARSERS,
 * and EXTENSION macros take arrays because their counts are derived with
 * sizeof; passing a pointer does not provide a valid element count.
 */

#define APARSE_EZ_OPTION(type_, action_, nargs_, \
        shortopt_, longopt_, \
        out_val_, size_, help_) \
    { \
        .kind = APARSE_ARGUMENT_OPTION, \
        .type = (type_), \
        .action = (action_), \
        .shortopt = (shortopt_), \
        .longopt = (longopt_), \
        .help = (help_), \
        .out_val = (out_val_), \
        .size = (size_), \
        .nargs = (nargs_) \
    }

#define APARSE_EZ_POSITIONAL(type_, action_, nargs_, \
        metavar_, out_val_, size_, help_) \
    { \
        .kind = APARSE_ARGUMENT_POSITIONAL, \
        .type = (type_), \
        .action = (action_), \
        .metavar = (metavar_), \
        .help = (help_), \
        .out_val = (out_val_), \
        .size = (size_), \
        .nargs = (nargs_) \
    }

#define APARSE_EZ_STRING(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ_OPTION( \
        APARSE_TYPE_STRING, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        shortopt_, longopt_, out_val_, APARSE_STRING_UNBOUNDED, help_)

#define APARSE_EZ_INT(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ_OPTION( \
        APARSE_TYPE_INT, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        shortopt_, longopt_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_UINT(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ_OPTION( \
        APARSE_TYPE_UINT, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        shortopt_, longopt_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_FLOAT(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ_OPTION( \
        APARSE_TYPE_FLOAT, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        shortopt_, longopt_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_DOUBLE(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ_OPTION( \
        APARSE_TYPE_DOUBLE, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        shortopt_, longopt_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ__FLAG(action_, shortopt_, longopt_, out_val_, help_) \
    { \
        .kind = APARSE_ARGUMENT_FLAG, \
        .type = APARSE_TYPE_BOOL, \
        .action = (action_), \
        .shortopt = (shortopt_), \
        .longopt = (longopt_), \
        .help = (help_), \
        .out_val = (out_val_), \
        .size = sizeof(*(out_val_)), \
        .nargs = APARSE_NARGS_NONE \
    }

#define APARSE_EZ_FLAG(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ__FLAG( \
        APARSE_ACTION_STORE_TRUE, shortopt_, longopt_, out_val_, help_)

#define APARSE_EZ_FLAG_FALSE(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ__FLAG( \
        APARSE_ACTION_STORE_FALSE, shortopt_, longopt_, out_val_, help_)

#define APARSE_EZ_COUNT(shortopt_, longopt_, out_val_, help_) \
    { \
        .kind = APARSE_ARGUMENT_FLAG, \
        .type = APARSE_TYPE_INT, \
        .action = APARSE_ACTION_COUNT, \
        .shortopt = (shortopt_), \
        .longopt = (longopt_), \
        .help = (help_), \
        .out_val = (out_val_), \
        .size = sizeof(*(out_val_)), \
        .nargs = APARSE_NARGS_NONE \
    }

#define APARSE_EZ_COUNT_UINT(shortopt_, longopt_, out_val_, help_) \
    { \
        .kind = APARSE_ARGUMENT_FLAG, \
        .type = APARSE_TYPE_UINT, \
        .action = APARSE_ACTION_COUNT, \
        .shortopt = (shortopt_), \
        .longopt = (longopt_), \
        .help = (help_), \
        .out_val = (out_val_), \
        .size = sizeof(*(out_val_)), \
        .nargs = APARSE_NARGS_NONE \
    }

#define APARSE_EZ_POSITIONAL_STRING(metavar_, out_val_, help_) \
    APARSE_EZ_POSITIONAL( \
        APARSE_TYPE_STRING, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        metavar_, out_val_, APARSE_STRING_UNBOUNDED, help_)

#define APARSE_EZ_POSITIONAL_INT(metavar_, out_val_, help_) \
    APARSE_EZ_POSITIONAL( \
        APARSE_TYPE_INT, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        metavar_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_POSITIONAL_UINT(metavar_, out_val_, help_) \
    APARSE_EZ_POSITIONAL( \
        APARSE_TYPE_UINT, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        metavar_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_POSITIONAL_FLOAT(metavar_, out_val_, help_) \
    APARSE_EZ_POSITIONAL( \
        APARSE_TYPE_FLOAT, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        metavar_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_POSITIONAL_DOUBLE(metavar_, out_val_, help_) \
    APARSE_EZ_POSITIONAL( \
        APARSE_TYPE_DOUBLE, APARSE_ACTION_STORE, APARSE_NARGS_NONE, \
        metavar_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_SUBPARSER(name_, help_, children_) \
    { \
        .kind = APARSE_ARGUMENT_SUBPARSER, \
        .longopt = (name_), \
        .help = (help_), \
        .children = (children_), \
        .children_count = sizeof(children_) / sizeof((children_)[0]) \
    }

#define APARSE_EZ_SUBPARSERS(metavar_, subparsers_) \
    { \
        .kind = APARSE_ARGUMENT_SUBPARSERS, \
        .metavar = (metavar_), \
        .children = (subparsers_), \
        .children_count = sizeof(subparsers_) / sizeof((subparsers_)[0]) \
    }

#define APARSE_EZ_EXTENSION(extension_args_) \
    { \
        .kind = APARSE_ARGUMENT_EXTENSION, \
        .children = (extension_args_), \
        .children_count = sizeof(extension_args_) / sizeof((extension_args_)[0]) \
    }

#define APARSE_EZ_HELP(shortopt_, longopt_, help_) \
    { \
        .kind = APARSE_ARGUMENT_HELP, \
        .shortopt = (shortopt_), \
        .longopt = (longopt_), \
        .help = (help_) \
    }

#define APARSE_EZ_GROUP(group_args_, group_name_) \
    { \
        .kind = APARSE_ARGUMENT_GROUP, \
        .children = (group_args_), \
        .children_count = sizeof(group_args_) / sizeof((group_args_)[0]), \
        .group_name = (group_name_) \
    }

/* =========================================================================
 * Parser configuration
 * ========================================================================= */

typedef enum
{
    APARSE_BUILTIN_ACTION_NONE,
    APARSE_BUILTIN_ACTION_HELP,
    APARSE_BUILTIN_ACTION_VERSION,
    APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT,
    APARSE_BUILTIN_ACTION_COMPLETION,
    APARSE_BUILTIN_ACTION_COUNT
} aparse_builtin_action_kind_t;

/* One literal short and/or long trigger spelling. */
typedef struct
{
    const char *shortopt;
    const char *longopt;
    const char *metavar;
    const char *help;
    bool hidden;
} aparse_builtin_action_t;

/* Parser allocator and reserved help/version/completion-script spellings.
 * Parsing requires a non-NULL config with realloc and free callbacks; malloc
 * is optional. NULL trigger members disable that spelling. The default config
 * uses the system allocator, -h/--help, -v/--version, and
 * --completion-script SHELL. Keep userdata valid until all allocations made
 * through this config have been released. */
typedef struct aparse_config
{
    aparse_alloc_t alloc;
    aparse_builtin_action_t builtin_actions[APARSE_BUILTIN_ACTION_COUNT];
    int space_per_indent;
    int start_idx;
    char option_delim;
} aparse_config_t;

extern const aparse_config_t aparse_default_config;


/* =========================================================================
 * User input errors
 * ========================================================================= */

/* User-input outcomes are returned as APARSE_ERR_USER and detailed in the
 * result. HELP and VERSION are control-flow requests, not malformed input. */
typedef enum
{
    APARSE_UERR_OK, /* No user-level condition occurred. */

    APARSE_UERR_BUILTIN_ACTION, /* A configured builtin trigger (help, version, etc) matched; parsing stopped. */

    APARSE_UERR_MISSING_VALUE, /* An option/nargs argument lacked required values. */
    APARSE_UERR_INVALID_VALUE, /* A token could not be converted to its declared type. */
    APARSE_UERR_VALUE_OVERFLOW, /* A value exceeded the numeric range or string buffer. */
    APARSE_UERR_VALUE_UNDERFLOW, /* A numeric value was below range or underflowed. */
    APARSE_UERR_VERIFICATION, /* A verify callback rejected a converted value. */

    APARSE_UERR_UNEXPECTED_ARGUMENT, /* A root-scope token matched no argument. */
    APARSE_UERR_MISSING_POSITIONAL, /* A required positional/command selector was absent. */

    APARSE_UERR_UNKNOWN_COMMAND, /* A SUBPARSERS token matched no child longopt. */

    APARSE__UERR_COUNT /* Sentinel: number of user-error values; not an outcome. */
} aparse_user_error_t;


/* =========================================================================
 * Library status codes
 * ========================================================================= */

/* Operation status. APARSE_ERR_USER carries the detailed outcome in
 * result->user_error. Other statuses indicate API, specification, allocation,
 * depth, encoding, buffer, or internal failures; diagnostic fields may be incomplete.
 * Some enumerated statuses are reserved and are not produced by the current argv
 * implementation. */
typedef enum
{
    APARSE_ERR_OK = 0, /* Operation completed successfully. */

    APARSE_ERR_UNIMPLEMENTED, /* The requested operation has no implementation. */
    APARSE_ERR_INVALID_ARGUMENT, /* A required API argument is NULL or invalid. */

    APARSE_ERR_INVALID_SPEC, /* An argument kind, action, or nargs encoding is invalid. */
    APARSE_ERR_DUPLICATE_NAME, /* Reserved: duplicate names; argv parsing does not emit it. */
    APARSE_ERR_INVALID_TYPE, /* The type is unsupported for the requested conversion/action. */
    APARSE_ERR_INVALID_SIZE, /* The destination size is unsupported for its type. */
    APARSE_ERR_INVALID_DESTINATION, /* A required output destination is NULL or unusable. */
    APARSE_ERR_TOO_DEEP, /* Parsing would exceed APARSE_MAX_DEPTH active scopes. */

    APARSE_ERR_OUT_OF_MEMORY, /* An allocator callback failed to provide storage. */
    APARSE_ERR_SIZE_OVERFLOW, /* An allocation size or capacity calculation overflowed. */

    APARSE_ERR_INVALID_CMDLINE, /* Reserved for command-line string parsing. */
    APARSE_ERR_INVALID_ENCODING, /* Input contains malformed encoded data. */
    APARSE_ERR_INCOMPLETE_INPUT, /* Input ends in the middle of an encoded character. */
    APARSE_ERR_BUFFER_TOO_SMALL, /* Output buffer cannot hold the next converted character. */

    APARSE_ERR_USER, /* Input caused a user outcome; inspect result->user_error. */

    APARSE_ERR_INTERNAL, /* An unexpected internal consistency failure occurred. */

    APARSE__ERR_COUNT /* Sentinel: number of library statuses; not a status. */
} aparse_error_t;

/* =========================================================================
 * Parse result types
 * ========================================================================= */

/* A selected SUBPARSER entry and its recursively selected descendants.
 * children.data is an array of node values. The result root has command ==
 * NULL; its children are selected top-level commands. The tree is owned by
 * the result and released by aparse_destroy_result(). */
typedef struct aparse_subcommand_node
{
    const aparse_argument_t *command;
    aparse_array_t children; /* aparse_subcommand_node_t[] */
} aparse_subcommand_node_t;

typedef struct
{
    const aparse_argument_t *args;
    size_t args_count;
} aparse_stack_frame_t;

typedef enum
{
    APARSE_COMPLETION_NONE,
    APARSE_COMPLETION_BASH,
    APARSE_COMPLETION_POWERSHELL,
    APARSE_COMPLETION_COUNT
} aparse_completion_shell_t;

typedef struct aparse_completion
{
    aparse_completion_shell_t shell;
    size_t current_word;
    size_t current_position;
    const char *command_line;
    const char *word_breaks;
    aparse_array_t words;
} aparse_completion_t;

#define APARSE_ERROR_MESSAGE_SIZE 512

/* Tokenized command-line storage owned by aparse_result_t. tok and
 * utf16_toks are pointer arrays whose entries point into their respective
 * contiguous token-storage allocations. Each token is NUL-terminated.
 * tok_count includes argv[0]. The arrays and their token data are released by
 * aparse_destroy_result(); do not free or modify them. */
typedef struct
{
    char **tok;
    uint16_t **utf16_toks;
    size_t tok_count;
} aparse_cmdline_t;

/*
 * Parse outputs and diagnostics. Argument definitions are borrowed; input
 * tokens are copied into result-owned UTF-8 and UTF-16 token views. Dynamically
 * allocated arrays and the selected command tree also belong to the result
 * and must be released with aparse_destroy_result().
 *
 * user_error is APARSE_UERR_OK on success or identifies the user outcome for
 * APARSE_ERR_USER. verification_error is the callback's borrowed message for
 * a verification failure. expected_count is set for missing-value errors.
 * arg and value identify relevant definitions/input where available;
 * arg_count describes the scope for help/version/completion-script requests.
 * stack contains the parsed scope chain for every parse, including partial
 * command paths that end in a user error. builtin_action_name is the
 * configured trigger spelling. For errors while parsing a built-in action's
 * value, arg is an internal built-in action marker rather than an
 * aparse_argument_t pointer. program points into cmdline.tok.
 * strings.data is const char *[] containing unexpected tokens or missing
 * positional names. subcommand_root contains selected commands.
 * Fields not relevant to an outcome may be zero or partially populated.
 */
typedef struct
{
    /* User outcome and associated details. */
    aparse_user_error_t user_error;
    char verification_error[APARSE_ERROR_MESSAGE_SIZE];
    size_t expected_count;

    /* Argument or command associated with the outcome. */
    const aparse_argument_t *arg;
    size_t arg_count;

    /* Parsed scope chain, from root to deepest selected subcommand. */
    aparse_stack_frame_t stack[APARSE_MAX_DEPTH];
    size_t stack_frame_count;

    aparse_builtin_action_kind_t builtin_action;
    aparse_completion_t completion;

    /* Program token; points into cmdline.tok. */
    const char *program;

    char *const *unexpected_args;
    size_t unexpected_args_count;
    aparse_array_t missing_args;

    /* Input value associated with a conversion or command error. */
    const char *value;

    /* Selected subcommand tree. */
    aparse_subcommand_node_t subcommand_root;

    /* UTF-8 and UTF-16 token views, available for every parse entry point. */
    aparse_cmdline_t cmdline;
} aparse_result_t;

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Error strings
 * ========================================================================= */

/* Return a static description; out-of-range values return "unknown error". */
const char *aparse_strerror(const aparse_error_t err);

/* Return a static description; out-of-range values return "unknown user error". */
const char *aparse_user_strerror(const aparse_user_error_t err);


/* =========================================================================
 * Parsing
 * ========================================================================= */

/* Write the current executable's basename when supported. A NULL buffer or
 * zero size is ignored; on lookup failure or unsupported platforms, writes
 * "unknown" when a nonempty buffer is supplied. */
void aparse_get_program_name(
        char *out_buf,
        const size_t size);


/*
 * Parse argv beginning at argv[1]; argv[0] is treated as the program name.
 * The result owns UTF-8 and UTF-16 token arrays in result->cmdline; each
 * token is separately NUL-terminated and both views remain valid until the
 * result is destroyed. Input argv strings are copied and must contain valid
 * UTF-8 so the UTF-16 view can be constructed.
 * argc must be positive, argv and result must be non-NULL, and args may be
 * NULL only when args_count is zero. config must provide realloc and free.
 *
 * The result is zeroed before parsing. APARSE_ERR_OK means parsing and scope
 * finalization completed. APARSE_ERR_USER reports invalid input or a
 * help/version request; inspect result->user_error. Other statuses report
 * library or API failures. Input tokens are copied; argument definitions are
 * borrowed.
 * Destination writes are not rolled back after an error. Arrays and command
 * nodes allocated before return remain result-owned and must be released by
 * aparse_destroy_result(), including after errors.
 */
aparse_error_t aparse_parse_from_argv(
        const int argc,
        char *const *argv,
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config,
        aparse_result_t *result);


/* Parse a Windows-style command line of cmdline_len bytes. The input need not
 * be NUL-terminated. Tokens are backed by result-owned storage and remain
 * valid until aparse_destroy_result() is called. */
aparse_error_t aparse_parse_from_win32_cmdline(
        const char *cmdline,
        const size_t cmdline_len,
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config,
        aparse_result_t *result);


/* =========================================================================
 * Output
 * ========================================================================= */

/* Print usage for the command path and argument scope represented by result.
 * Output goes to stderr by default; define APARSE_PRINT_TO_STDOUT when building
 * the library to direct output to stdout. */
void aparse_print_usage(
        const aparse_result_t *result);

/* Print the diagnostic corresponding to result->user_error, using the same
 * configured output stream as usage/help output. */
void aparse_print_error(
        const aparse_result_t *result,
        const aparse_config_t *config);

/* Print help for result->arg/result->arg_count when that context is present,
 * using the same configured output stream as usage output. */
void aparse_print_help(
        const aparse_result_t *result,
        const aparse_config_t *config);

/* Print the shell integration script selected by a successful
 * APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT request. Script text is written to
 * stdout so callers can use shell evaluation or redirect it to a file. */
void aparse_print_completion_script(
        const aparse_result_t *result);

/* Print NUL-delimited completion candidates to stdout. The result must come
 * from parsing the complete words before the word being completed. prefix is
 * that current word (or the portion before the cursor). If the result indicates
 * that an option or positional argument is waiting for a value, its
 * completion_fn, config supplies the configured built-in action spellings; 
 * NULL selects the default config. */
void aparse_print_completion(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_result_t *result,
        const aparse_config_t *config);


/* =========================================================================
 * Cleanup
 * ========================================================================= */

/* If array or config is NULL, do nothing. Otherwise free array->data with the
 * config's free callback when present, then reset the array. Pass a config with
 * the matching free callback to release storage correctly. */
void aparse_destroy_array(
        aparse_array_t *array,
        const aparse_config_t *config);

/* Release result-owned arrays and nested command nodes, then zero result.
 * Pass the allocator configuration used for parsing. NULL selects the default
 * config and is valid only for results allocated with that config. */
void aparse_destroy_result(
        aparse_result_t *result,
        const aparse_config_t *config);

bool aparse_dispatch_request(
        const aparse_argument_t *args,
        const size_t args_count,
        aparse_result_t *result,
        const aparse_config_t *config,
        const char *description,
        const char *epilog,
        const char *version);

/* =========================================================================
 * Encoding conversion utils
 * ========================================================================= */

typedef enum 
{
    APARSE_CONVERSION_STRICT = 0,
    APARSE_CONVERSION_LENIENT,
} aparse_conversion_mode_t;

/*
 * Convert UTF-8 to UTF-16. src may be NULL only when src_len is zero.
 * src_len is measured in bytes. dest_len must be non-NULL. dest may be NULL
 * only when dest_capacity is zero, in which case the function performs a
 * size query and stores the exact required number of UTF-16 code units in
 * *dest_len. Otherwise, dest_capacity is measured in UTF-16 code units.
 *
 * APARSE_CONVERSION_STRICT rejects malformed or incomplete UTF-8 sequences.
 * APARSE_CONVERSION_LENIENT replaces malformed input with U+FFFD.
 *
 * Conversion is all-or-nothing. APARSE_ERR_OK means conversion completed or
 * the size query succeeded. APARSE_ERR_BUFFER_TOO_SMALL means the destination
 * capacity is insufficient; *dest_len receives the required capacity and
 * dest remains unchanged. Other errors indicate invalid arguments, encoding
 * errors, or size overflow. The destination is not null-terminated.
 */
aparse_error_t aparse_convert_utf8_to_utf16(
    const uint8_t *src,
    size_t src_len,
    uint16_t *dest,
    size_t dest_capacity,
    size_t *dest_len,
    aparse_conversion_mode_t mode);

/*
 * Convert UTF-16 to UTF-8. src may be NULL only when src_len is zero.
 * src_len is measured in UTF-16 code units. dest_len must be non-NULL.
 * dest may be NULL only when dest_capacity is zero, in which case the
 * function performs a size query and stores the exact required number of
 * UTF-8 bytes in *dest_len. Otherwise, dest_capacity is measured in bytes.
 *
 * APARSE_CONVERSION_STRICT rejects unpaired UTF-16 surrogates.
 * APARSE_CONVERSION_LENIENT replaces unpaired surrogates with U+FFFD.
 *
 * Conversion is all-or-nothing. APARSE_ERR_OK means conversion completed or
 * the size query succeeded. APARSE_ERR_BUFFER_TOO_SMALL means the destination
 * capacity is insufficient; *dest_len receives the required capacity and
 * dest remains unchanged. Other errors indicate invalid arguments, encoding
 * errors, or size overflow. The destination is not null-terminated.
 */
aparse_error_t aparse_convert_utf16_to_utf8(
    const uint16_t *src,
    size_t src_len,
    uint8_t *dest,
    size_t dest_capacity,
    size_t *dest_len,
    aparse_conversion_mode_t mode);

#ifdef __cplusplus 
}
#endif

#endif
