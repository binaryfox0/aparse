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
#include <stddef.h>

/* =========================================================================
 * Configuration constants and macros
 * ========================================================================= */

#define APARSE_MAX_DEPTH          8
#define APARSE_STRING_UNBOUNDED   0

#define APARSE__NARGS_SHIFT       (sizeof(size_t) * CHAR_BIT - 2)

#define APARSE_NARGS_MODE_MASK    ((size_t)0x3 << APARSE__NARGS_SHIFT)
#define APARSE_NARGS_NONE         0
#define APARSE_NARGS_EXACT        1
#define APARSE_NARGS_MINIMUM      2
#define APARSE_NARGS_MAXIMUM      3

#define APARSE_NARGS_MODE(n)      \
    (((n) & APARSE_NARGS_MODE_MASK) >> APARSE__NARGS_SHIFT)
#define APARSE_NARGS_COUNT(n)     ((n) & ~APARSE_NARGS_MODE_MASK)

/* Integer-constant-expression assertion for static initializers. */
#define APARSE__STATIC_ASSERT_EXPR(c) \
    (0 * sizeof(char[(c) ? 1 : -1]))

#define APARSE_NARGS(m, v) \
    (APARSE__STATIC_ASSERT_EXPR((m) <= APARSE_NARGS_MAXIMUM) + \
     APARSE__STATIC_ASSERT_EXPR((v) <= ~APARSE_NARGS_MODE_MASK) + \
     (((size_t)(m) << APARSE__NARGS_SHIFT) | (size_t)(v)))

#define APARSE_PTR(type, value) (type[1]){(value)}


/* =========================================================================
 * Allocator and dynamic array
 * ========================================================================= */

/*
 * Custom allocator callbacks.
 *
 * All callbacks receive the allocator's userdata pointer.
 * The userdata must remain valid until all allocations made through this
 * allocator have been released.
 */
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

typedef struct
{
    void *data;
    size_t size;
    size_t capacity;
} aparse_array_t;


/* =========================================================================
 * Argument types, kinds, and actions
 * ========================================================================= */

/* Type of value stored in an argument's destination. */
typedef enum
{
    APARSE_TYPE_STRING,
    APARSE_TYPE_INT,
    APARSE_TYPE_UINT,
    APARSE_TYPE_FLOAT,
    APARSE_TYPE_DOUBLE,
    APARSE_TYPE_BOOL
} aparse_argument_type_t;

/* How an argument is interpreted on the command line. */
typedef enum
{
    APARSE_ARGUMENT_POSITIONAL,
    APARSE_ARGUMENT_FLAG,
    APARSE_ARGUMENT_OPTION,
    APARSE_ARGUMENT_SUBPARSER,
    APARSE_ARGUMENT_SUBPARSERS,
    APARSE_ARGUMENT_EXTENSION
} aparse_argument_kind_t;

typedef enum
{
    APARSE_ACTION_STORE = 0,
    APARSE_ACTION_APPEND,
    APARSE_ACTION_COUNT,
    /* store_true is the default action of boolean */
    APARSE_ACTION_STORE_TRUE = APARSE_ACTION_STORE,
    APARSE_ACTION_STORE_FALSE = 3
} aparse_action_t;


/* =========================================================================
 * Argument verification
 * ========================================================================= */

typedef struct aparse_argument aparse_argument_t;
typedef const char *aparse_verify_result_t;
typedef aparse_verify_result_t (*aparse_verify_fn)(
        void *userdata,
        const aparse_argument_t *arg,
        const void *value);

typedef struct
{
    aparse_verify_fn verify_fn;
    void *userdata;
} aparse_verify_t;


/* =========================================================================
 * Argument definition
 * ========================================================================= */

/*
 * Describes an argument or subcommand.
 * 
 * Argument definitions are borrowed by the parser and must remain valid
 * throughout the parsing process. The parser does not modify them.
 * 
 * longopt and shortopt specify the option names, including their prefixes.
 * Users may choose their preferred prefixes, such as "--", "-", or "/".
 * 
 * ptr points to the destination where the parsed value is stored.
 * 
 * size specifies the destination storage size in bytes. For append actions
 * or nargs modes minimum and maximum, it instead specifies the size of
 * each destination element.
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
    aparse_verify_t verify;

    const struct aparse_argument *children;
    size_t children_count;
};


/* =========================================================================
 * EZ API
 * ========================================================================= */

/*
 * Convenience initializers for common argument definitions.
 *
 * These macros produce aparse_argument_t initializers and can be used in
 * static const argument arrays. For less common configurations, use a
 * designated initializer directly or the generic APARSE_EZ_OPTION and
 * APARSE_EZ_POSITIONAL macros.
 *
 * APARSE_EZ_STRING expects a char ** destination for dynamically managed
 * string storage. Use the generic macros with an explicit size for a fixed
 * caller-provided buffer.
 *
 * APARSE_EZ_SUBPARSERS expects children to be an actual array, not a pointer.
 */

#define APARSE_EZ__NARGS_ONE \
    APARSE_NARGS(APARSE_NARGS_EXACT, 1)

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
        APARSE_TYPE_STRING, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
        shortopt_, longopt_, out_val_, APARSE_STRING_UNBOUNDED, help_)

#define APARSE_EZ_INT(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ_OPTION( \
        APARSE_TYPE_INT, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
        shortopt_, longopt_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_UINT(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ_OPTION( \
        APARSE_TYPE_UINT, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
        shortopt_, longopt_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_FLOAT(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ_OPTION( \
        APARSE_TYPE_FLOAT, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
        shortopt_, longopt_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_DOUBLE(shortopt_, longopt_, out_val_, help_) \
    APARSE_EZ_OPTION( \
        APARSE_TYPE_DOUBLE, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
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
        APARSE_TYPE_STRING, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
        metavar_, out_val_, APARSE_STRING_UNBOUNDED, help_)

#define APARSE_EZ_POSITIONAL_INT(metavar_, out_val_, help_) \
    APARSE_EZ_POSITIONAL( \
        APARSE_TYPE_INT, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
        metavar_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_POSITIONAL_UINT(metavar_, out_val_, help_) \
    APARSE_EZ_POSITIONAL( \
        APARSE_TYPE_UINT, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
        metavar_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_POSITIONAL_FLOAT(metavar_, out_val_, help_) \
    APARSE_EZ_POSITIONAL( \
        APARSE_TYPE_FLOAT, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
        metavar_, out_val_, sizeof(*(out_val_)), help_)

#define APARSE_EZ_POSITIONAL_DOUBLE(metavar_, out_val_, help_) \
    APARSE_EZ_POSITIONAL( \
        APARSE_TYPE_DOUBLE, APARSE_ACTION_STORE, APARSE_EZ__NARGS_ONE, \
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

/* =========================================================================
 * Parser configuration
 * ========================================================================= */

typedef struct
{
    const char *shortopt;
    const char *longopt;
} aparse_action_trigger_t;

/*
 * Parser configuration.
 *
 * If config is NULL, the default system allocator is used.
 *
 * If a custom allocator is provided, all three callbacks must be valid.
 */
typedef struct
{
    aparse_alloc_t alloc;
    aparse_action_trigger_t help;
    aparse_action_trigger_t version;
} aparse_config_t;

extern const aparse_config_t aparse_default_config;


/* =========================================================================
 * User input errors
 * ========================================================================= */

/*
 * Describes the reason parsing stopped due to command-line input.
 *
 * These values are reported through aparse_result_t.
 *
 * APARSE_UERR_OK indicates that no user-level condition was reported.
 *
 * APARSE_UERR_HELP indicates that the user requested help. It is a
 * control-flow outcome, not an invalid-input error.
 */
typedef enum
{
    APARSE_UERR_OK,

    APARSE_UERR_HELP,
    APARSE_UERR_VERSION,

    /* Option errors */
    APARSE_UERR_MISSING_VALUE,
    APARSE_UERR_INVALID_VALUE,
    APARSE_UERR_VALUE_OVERFLOW,
    APARSE_UERR_VALUE_UNDERFLOW,
    APARSE_UERR_VERIFICATION,

    /* Argument errors */
    APARSE_UERR_UNEXPECTED_ARGUMENT,
    APARSE_UERR_MISSING_POSITIONAL,

    /* Command errors */
    APARSE_UERR_UNKNOWN_COMMAND,

    APARSE__UERR_COUNT
} aparse_user_error_t;


/* =========================================================================
 * Library status codes
 * ========================================================================= */

/*
 * Return status of parser operations.
 *
 * APARSE_ERR_OK:
 *     Parsing completed successfully.
 *
 * APARSE_ERR_HELP:
 *     A help request was encountered. This is a control-flow status,
 *     not an actual error. Parsing stops and the status propagates through
 *     nested parsing layers.
 *
 * APARSE_ERR_USER:
 *     Command-line input was invalid. Detailed information is available
 *     through aparse_result_t.
 *
 * Other APARSE_ERR_* values:
 *     A library, API, resource, or internal failure occurred.
 *
 * Result contract:
 *
 *     APARSE_ERR_OK:
 *         result->user_error == APARSE_UERR_OK
 *
 *     APARSE_ERR_HELP:
 *         result->user_error == APARSE_UERR_HELP
 *
 *     APARSE_ERR_USER:
 *         result->user_error != APARSE_UERR_OK
 *         and result->user_error != APARSE_UERR_HELP
 *
 *     Other errors:
 *         Result diagnostic fields are not guaranteed to be populated.
 */
typedef enum
{
    APARSE_ERR_OK = 0,

    /* API usage errors */
    APARSE_ERR_UNIMPLEMENTED,
    APARSE_ERR_INVALID_ARGUMENT,

    /* Argument definition errors */
    APARSE_ERR_INVALID_SPEC,
    APARSE_ERR_DUPLICATE_NAME,
    APARSE_ERR_INVALID_TYPE,
    APARSE_ERR_INVALID_SIZE,
    APARSE_ERR_INVALID_DESTINATION,
    APARSE_ERR_TOO_DEEP,

    /* Resource errors */
    APARSE_ERR_OUT_OF_MEMORY,
    APARSE_ERR_SIZE_OVERFLOW,

    /* Input/source handling errors */
    APARSE_ERR_INVALID_CMDLINE,
    APARSE_ERR_INVALID_ENCODING,

    /* User input errors */
    APARSE_ERR_USER,

    /* Internal errors */
    APARSE_ERR_INTERNAL,

    APARSE__ERR_COUNT
} aparse_error_t;


/* =========================================================================
 * Parse result types
 * ========================================================================= */

/*
 * A selected subcommand and its selected descendants.
 *
 * command points to the subcommand's argument definition.
 * children.data stores an array of aparse_subcommand_node_t values (not
 * pointers). The root node in aparse_result_t has command == NULL and stores
 * the selected top-level subcommands in children.
 *
 * The complete tree is owned by aparse_result_t and must not be freed
 * separately.
 */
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


/*
 * Stores information produced during parsing.
 *
 * Dynamically allocated result storage is owned by the parser.
 * Call aparse_destroy_result() to release it.
 *
 * Argument definitions and input strings are borrowed.
 *
 * user_error:
 *     APARSE_UERR_OK means no user-level condition occurred.
 *     APARSE_UERR_HELP means help was requested.
 *     Other values describe invalid command-line input.
 *
 * scope_path:
 *     Path to the command scope containing the argument that triggered
 *     the error.
 *
 * arg:
 *     Argument definition associated with the condition, if applicable.
 *
 * strings:
 *     Additional strings associated with the condition. Their meaning
 *     depends on user_error.
 *
 * value:
 *     Input value associated with the condition, if applicable.
 */
typedef struct
{
    /* Errors */
    aparse_user_error_t user_error;
    const char *verification_error;
    size_t expected_count;

    /* Argument context */
    const aparse_argument_t *arg;
    size_t arg_count;

    /* Scope / execution stack */
    aparse_stack_frame_t stack[APARSE_MAX_DEPTH];
    size_t stack_frame_count;

    aparse_array_t strings;

    /* Parsed value */
    const char *value;

    /* Subcommands */
    aparse_subcommand_node_t subcommand_root;
} aparse_result_t;

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Error strings
 * ========================================================================= */

/* Returns a description of a library status code. */
const char *aparse_strerror(const aparse_error_t err);

/* Returns a description of a user-level condition. */
const char *aparse_user_strerror(const aparse_user_error_t err);


/* =========================================================================
 * Parsing
 * ========================================================================= */

/*
 * Retrieves the executable name from the process command line.
 *
 * out_buf:
 *     Destination buffer.
 *
 * size:
 *     Capacity of the destination buffer.
 */
void aparse_get_program_name(
        char *out_buf,
        const size_t size);


/*
 * Parses command-line arguments from argv.
 *
 * argc, argv:
 *     Command-line arguments. Input strings are borrowed and must remain
 *     valid while the result is being inspected.
 *
 * args, args_count:
 *     Argument definitions for the root command.
 *
 * config:
 *     Optional parser configuration. NULL selects the default allocator.
 *
 * result:
 *     Receives parsing results and diagnostics.
 *
 * Returns:
 *     APARSE_ERR_OK on successful parsing.
 *     APARSE_ERR_HELP when help was requested.
 *     APARSE_ERR_USER when command-line input is invalid.
 *     Another APARSE_ERR_* value on library/API failure.
 *
 * The result must be released with aparse_destroy_result() when no longer
 * needed, provided it was initialized according to the implementation's
 * result-initialization contract.
 */
aparse_error_t aparse_parse_from_argv(
        const int argc,
        char *const *argv,
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config,
        aparse_result_t *result);


/*
 * Parses arguments from a command-line string.
 *
 * The command-line string is borrowed and must remain valid while the
 * result is being inspected.
 *
 * Return-value and result contracts are identical to
 * aparse_parse_from_argv().
 */
aparse_error_t aparse_parse_from_cmdline(
        const char *cmdline,
        const size_t cmdline_len,
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_config_t *config,
        aparse_result_t *result);


/* =========================================================================
 * Output
 * ========================================================================= */

/* Prints usage information for the selected command. */
void aparse_print_usage(
        const aparse_result_t *result);

/* Prints user-input diagnostics from a parse result. */
void aparse_print_error(
        const aparse_result_t *result);

/* Prints help for the specified command. */
void aparse_print_help(
        const aparse_result_t *result);


/* =========================================================================
 * Cleanup
 * ========================================================================= */

/* Releases storage owned by a dynamic array. */
void aparse_destroy_array(
        aparse_array_t *array,
        const aparse_config_t *config);

/*
 * Releases all memory owned by the result, including every nested
 * subcommand node and its child array.
 *
 * Pass the same allocator configuration used to parse the result. NULL uses
 * aparse_default_config and is valid when the default allocator was used.
 * Must be called once for every initialized result.
 */
void aparse_destroy_result(
        aparse_result_t *result,
        const aparse_config_t *config);

#ifdef __cplusplus 
}
#endif

#endif
