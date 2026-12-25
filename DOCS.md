# aparse documentation

[English](DOCS.md) · [Tiếng Việt](DOCS.vi.md)

The following reference documents the public API and supported parser behavior.

## Build

The project uses CMake:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

Include the public header:

```c
#include <aparse/aparse.h>
```

## Quick start

```c
#include <stdbool.h>
#include <stdio.h>
#include <aparse/aparse.h>

int main(int argc, char **argv)
{
    bool verbose = false;
    int exit_code = 0;

    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG("-q", "--verbose", &verbose,
                       "enable verbose output")
    };

    aparse_result_t result = {0};
    aparse_error_t status = aparse_parse_from_argv(
        argc, argv, args, sizeof(args) / sizeof(args[0]),
        &aparse_default_config, &result);

    if(status == APARSE_ERR_OK)
    {
        /* Parsing succeeded. */
    }
    else if(status == APARSE_ERR_USER)
    {
        if(result.user_error == APARSE_UERR_BUILTIN_ACTION)
        {
            switch(result.builtin_action)
            {
                case APARSE_BUILTIN_ACTION_HELP:
                    aparse_print_usage(&result);
                    aparse_print_help(&result, &aparse_default_config);
                    break;

                case APARSE_BUILTIN_ACTION_VERSION:
                    /* Print application-specific version information. */
                    break;

                case APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT:
                    aparse_print_completion_script(&result);
                    break;

                default:
                    aparse_print_error(&result);
                    exit_code = 1;
                    break;
            }
        }
        else
        {
            aparse_print_error(&result);
            exit_code = 1;
        }
    }
    else
    {
        fprintf(stderr, "aparse: %s\n", aparse_strerror(status));
        exit_code = 1;
    }

    aparse_destroy_result(&result, &aparse_default_config);
    return exit_code;
}
```

`argv[0]` is treated as the executable name. Parsing starts at `argv[1]`.

The default parser configuration provides:

- Allocator: `malloc`, `realloc`, and `free`
- Help: `-h` and `--help`
- Version: `-v` and `--version`
- Completion script: `--completion-script SHELL` (Bash, PowerShell)

A custom configuration must provide `realloc` and `free`. `malloc` is optional; when omitted, allocation uses `realloc(userdata, NULL, size)`.

## Argument kinds

| Kind | Meaning |
|---|---|
| `APARSE_ARGUMENT_POSITIONAL` | Unmatched token consumed in positional-definition order |
| `APARSE_ARGUMENT_FLAG` | Option with no value; supports true, false, and count actions |
| `APARSE_ARGUMENT_OPTION` | Named option with one or more values |
| `APARSE_ARGUMENT_SUBPARSER` | One named subcommand in a subparsers children array |
| `APARSE_ARGUMENT_SUBPARSERS` | Positional subcommand selector |
| `APARSE_ARGUMENT_EXTENSION` | Splice a child argument array into the current scope |

Option and flag names include caller-selected prefixes. Matching is literal and is not abbreviated. Options accept both separate values and `--name=value` syntax.

## EZ macros

These macros are intended for static or stack-created argument arrays:

- `APARSE_EZ_OPTION(type, action, nargs, shortopt, longopt, out, size, help)`
- `APARSE_EZ_POSITIONAL(type, action, nargs, metavar, out, size, help)`
- `APARSE_EZ_STRING(shortopt, longopt, out, help)`
- `APARSE_EZ_INT`, `APARSE_EZ_UINT`, `APARSE_EZ_FLOAT`, `APARSE_EZ_DOUBLE`
- `APARSE_EZ_FLAG`, `APARSE_EZ_FLAG_FALSE`
- `APARSE_EZ_COUNT`, `APARSE_EZ_COUNT_UINT`
- `APARSE_EZ_POSITIONAL_STRING`, `APARSE_EZ_POSITIONAL_INT`, `APARSE_EZ_POSITIONAL_UINT`, `APARSE_EZ_POSITIONAL_FLOAT`, `APARSE_EZ_POSITIONAL_DOUBLE`
- `APARSE_EZ_SUBPARSER(name, help, children_array)`
- `APARSE_EZ_SUBPARSERS(metavar, subparser_array)`
- `APARSE_EZ_EXTENSION(extension_args_array)`

`APARSE_EZ_STRING` expects `char **`; the destination points to a borrowed UTF-8 token in `result.cmdline.tok`. For a fixed `char[]` buffer, use `APARSE_EZ_OPTION` or `APARSE_EZ_POSITIONAL` with `sizeof(buffer)`.

`APARSE_EZ_SUBPARSERS` and `APARSE_EZ_SUBPARSER` require actual arrays, not the first element of a decayed pointer, because their macros calculate `sizeof(array) / sizeof(array[0])`.

## Value conversion

`aparse_argument_t.type` selects conversion:

- `APARSE_TYPE_STRING`: fixed `char[]` or borrowed `const char *` into `result.cmdline.tok`
- `APARSE_TYPE_UTF16_STRING`: fixed `uint16_t[]` or borrowed `const uint16_t *`. For bounded destinations, `.size` is the capacity in UTF-16 code units, including the terminating zero; for borrowed destinations, use `APARSE_STRING_UNBOUNDED`.
- `APARSE_TYPE_INT`: signed integer destination
- `APARSE_TYPE_UINT`: unsigned integer destination
- `APARSE_TYPE_FLOAT`: `float`
- `APARSE_TYPE_DOUBLE`: `double`
- `APARSE_TYPE_BOOL`: `bool`, used with flag actions

Integer parsing accepts signed or unsigned decimal input and `0x`, `0b`, and `0o` prefixes. Destination size must be 1, 2, 4, or 8 bytes. Floats and doubles use range and underflow checks. Fixed strings must have room for a terminating NUL; otherwise parsing reports `APARSE_UERR_VALUE_OVERFLOW`.

A custom verifier may reject a converted value:

```c
static const char *verify_mode(
    void *userdata,
    const aparse_argument_t *argument,
    const void *value)
{
    (void)userdata;
    (void)argument;
    return *(const int *)value >= 0 ? NULL : "mode must not be negative";
}
```

Verification runs after conversion. Failure is reported as `APARSE_UERR_VERIFICATION` and `verification_error` receives the callback string.

## Actions

- `APARSE_ACTION_STORE`: replace the destination with one parsed value
- `APARSE_ACTION_APPEND`: append values to an `aparse_array_t`
- `APARSE_ACTION_COUNT`: increment an integer or unsigned destination for every occurrence
- `APARSE_ACTION_STORE_TRUE`: set a bool destination to true
- `APARSE_ACTION_STORE_FALSE`: set a bool destination to false

For booleans, `APARSE_EZ_FLAG` stores true and `APARSE_EZ_FLAG_FALSE` stores false. Count actions require an integer or unsigned destination.

## Number of values

Use `APARSE_NARGS(mode, count)` in `nargs`:

| Mode | Behavior |
|---|---|
| `APARSE_NARGS_NONE` | Consume exactly one value for options/positionals; flags consume no values |
| `APARSE_NARGS(APARSE_NARGS_EXACT, v)` | Require exactly `v` values |
| `APARSE_NARGS(APARSE_NARGS_MINIMUM, v)` | Require at least `v` values; consume available consecutive values |
| `APARSE_NARGS(APARSE_NARGS_MAXIMUM, v)` | Consume at most `v` values |
| `APARSE_NARGS(APARSE_NARGS_UNTIL, v)` | Require at least `v` values and stop at `terminator` |

For `UNTIL`, set `terminator` to the token that ends the value list. The terminator is consumed and not stored.

Arguments with an APPEND action or any nargs mode other than `NONE` use an `aparse_array_t *` destination. `size` is the destination element size for append and minimum/maximum array storage. The parser reserves array storage, writes elements, and sets `array.size` during scope finalization.

## Defaults

Set `default_val` to a pointer containing the default value. Defaults are applied only to untouched arguments at scope finalization.

- Fixed-string defaults are copied up to the buffer capacity and NUL terminated.
- Unbounded strings copy the `const char *` value.
- Primitive defaults are copied using `arg->size` bytes.
- Positionals with a default are optional.
- Subcommands and array destinations do not apply defaults through `default_val`.

## Subcommands

A subcommand selector is a `APARSE_ARGUMENT_SUBPARSERS` positional-like entry. Each child is a `APARSE_ARGUMENT_SUBPARSER` whose `longopt` is the command name and `children` contains that command's arguments:

```c
static const aparse_argument_t run_args[] = {
    APARSE_EZ_FLAG(NULL, "--force", &force, "force the operation")
};

static const aparse_argument_t commands[] = {
    APARSE_EZ_SUBPARSER("run", "run an operation", run_args)
};

static const aparse_argument_t args[] = {
    APARSE_EZ_SUBPARSERS("COMMAND", commands)
};
```

Selected subcommands are recorded in `aparse_result_t.subcommand_root.children`. Each node contains the selected command definition and its selected descendant nodes. Nesting is limited by `APARSE_MAX_DEPTH`, currently 8.

An `APARSE_ARGUMENT_EXTENSION` entry flattens `children` into the current scope. It is not a subcommand boundary.

## Shell completion

An argument can generate value candidates dynamically with `completion_fn`.
The callback receives `userdata`, the
argument definition, the current prefix, and an emitter callback:

```c
#include <aparse/aparse.h>

typedef struct
{
    const char *const *values;
    size_t count;
} format_set_t;

static const char *const formats[] = {"json", "yaml"};
static char *format = NULL;
static format_set_t format_set = {
    formats, sizeof(formats) / sizeof(formats[0])
};

static bool complete_formats(
    void *userdata,
    const aparse_argument_t *arg,
    const char *prefix,
    aparse_completion_emit_fn emit,
    void *emit_userdata)
{
    const format_set_t *set = userdata;

    (void)arg;
    (void)prefix;

    for(size_t i = 0; i < set->count; i++)
    {
        if(!emit(emit_userdata, set->values[i]))
            return false;
    }

    return true;
}

static const aparse_argument_t args[] = {
    {
        .kind = APARSE_ARGUMENT_OPTION,
        .type = APARSE_TYPE_STRING,
        .longopt = "--format",
        .out_val = &format,
        .size = APARSE_STRING_UNBOUNDED,
        .userdata = &format_set,
        .completion_fn = complete_formats
    }
};
```

The callback emits complete candidate strings; aparse filters them against the
current prefix and writes NUL-delimited candidates to stdout. Return `false`
when candidate generation fails. The callback receives `userdata`, so the 
same application context can be shared by validation and completion. 
For `--option=value`, the callback receives only the value portion as 
its prefix and the emitter restores the option spelling.

To generate shell candidates, parse the complete words preceding the word being
completed, then call `aparse_print_completion(&result, prefix, config)`. The
result's `stack` records the root-to-deepest selected command scopes, including
when parsing reports a missing positional or option value. Completion discovers
options and subcommands from those definitions, recursively flattening
`APARSE_ARGUMENT_EXTENSION` entries.

The built-in `--completion-script SHELL` action supports `bash` and
`powershell`. `aparse_print_completion_script()` prints the generated shell
registration code.

Activate Bash completion with:

```bash
eval "$(myapp --completion-script=bash)"
```

Activate PowerShell completion with:

```powershell
myapp --completion-script=powershell | Out-String | Invoke-Expression
```

The Bash and PowerShell integrations invoke the application with
`__complete SHELL ...` and use NUL-delimited candidate output. The PowerShell
script registers explicit command names on all supported versions. On
PowerShell 7.6 and newer, it also registers a path-aware `-NativeFallback`
completer, allowing relative and absolute paths to resolve to the same
executable. Since PowerShell permits only one native fallback completer per
session, set `$env:APARSE_DISABLE_NATIVE_FALLBACK = '1'` before evaluating the
script to keep an existing fallback registration.

## Parsing API

### `aparse_parse_from_argv`

```c
aparse_error_t aparse_parse_from_argv(
    int argc,
    char *const *argv,
    const aparse_argument_t *args,
    size_t args_count,
    const aparse_config_t *config,
    aparse_result_t *result);
```

The implementation requires:

- `argc > 0`
- a non-NULL `argv`
- a valid `config` with `realloc` and `free` callbacks
- a non-NULL `result`
- `args != NULL` if `args_count > 0`

The parser rejects missing values and required positionals, unknown commands, unexpected root arguments, invalid/overflowing values, verification failures, and invalid specifications. Input tokens are copied into `result.cmdline`; argument definitions remain borrowed and must remain valid while the result is inspected.

The result is zeroed at the start of parsing. Allocate it with `{0}` and release parser-owned storage once parsing is complete.

### `aparse_parse_from_win32_cmdline`

```c
aparse_error_t aparse_parse_from_win32_cmdline(
    const char *cmdline,
    size_t cmdline_len,
    const aparse_argument_t *args,
    size_t args_count,
    const aparse_config_t *config,
    aparse_result_t *result);
```

This parses a Windows-style command-line string on any supported build platform.
`cmdline_len` is measured in bytes; the input does not need to be NUL-terminated.
The parsed argument strings are stored in result-owned memory and remain valid
until `aparse_destroy_result()` is called. The same tokenized input is exposed
for every parse entry point through `result.cmdline`:

- `cmdline.tok` is a `char **` array of NUL-terminated UTF-8 tokens.
- `cmdline.utf16_toks` is a `uint16_t **` array of corresponding NUL-terminated UTF-16 tokens.
- `cmdline.tok_count` is the number of tokens, including the program name.

Input tokens must be valid UTF-8. For each encoding, its pointer array and
contiguous token data share one allocation. Do not free or modify these buffers;
`aparse_destroy_result()` releases both views. A borrowed
`APARSE_TYPE_UTF16_STRING` value points directly into the matching UTF-16 token,
including the correct offset for an inline option value. Bounded UTF-16 values
are converted into the caller's buffer and always receive a terminating zero.

## Result and status handling

`aparse_error_t` describes library/API outcomes. `aparse_user_error_t` describes
command-line conditions stored in `result.user_error`.

```c
aparse_error_t status = aparse_parse_from_argv(...);

if(status == APARSE_ERR_OK)
{
    /* Parsing succeeded. */
}
else if(status == APARSE_ERR_USER)
{
    if(result.user_error == APARSE_UERR_BUILTIN_ACTION)
    {
        switch(result.builtin_action)
        {
            case APARSE_BUILTIN_ACTION_HELP:
                aparse_print_usage(&result);
                aparse_print_help(&result, &aparse_default_config);
                break;

            case APARSE_BUILTIN_ACTION_VERSION:
                /* Print application-specific version information. */
                break;

            case APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT:
                aparse_print_completion_script(&result);
                break;

            default:
                aparse_print_error(&result);
                break;
        }
    }
    else
    {
        aparse_print_error(&result);
    }
}
else
{
    fprintf(stderr, "%s\n", aparse_strerror(status));
}
```

Configured help, version, and completion-script triggers return `APARSE_ERR_USER`
with `result.user_error == APARSE_UERR_BUILTIN_ACTION`. Inspect
`result.builtin_action` to distinguish the requested action:

- `APARSE_BUILTIN_ACTION_HELP`
- `APARSE_BUILTIN_ACTION_VERSION`
- `APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT`

Invalid input uses:

- `APARSE_UERR_MISSING_VALUE`
- `APARSE_UERR_INVALID_VALUE`
- `APARSE_UERR_VALUE_OVERFLOW`
- `APARSE_UERR_VALUE_UNDERFLOW`
- `APARSE_UERR_VERIFICATION`
- `APARSE_UERR_UNEXPECTED_ARGUMENT`
- `APARSE_UERR_MISSING_POSITIONAL`
- `APARSE_UERR_UNKNOWN_COMMAND`

Use `aparse_strerror(status)` and `aparse_user_strerror(result.user_error)` for
textual status descriptions.

## Result fields

- `user_error`: the detected user condition
- `builtin_action`: the configured built-in action that matched, when `user_error` is `APARSE_UERR_BUILTIN_ACTION`
- `completion_kind`: the shell selected by a completion-script request
- `verification_error`: non-NULL verifier text when verification fails
- `expected_count`: expected value count for missing-value diagnostics
- `arg` and `arg_count`: argument definition context associated with the outcome
- `stack` and `stack_frame_count`: parsed root-to-deepest command scope frames
- `strings`: dynamically allocated diagnostic strings
- `value`: the input value associated with an error, when applicable
- `subcommand_root`: selected subcommand tree

For `APARSE_UERR_MISSING_POSITIONAL` and `APARSE_UERR_UNEXPECTED_ARGUMENT`, `strings` contains the names or unexpected tokens. For `APARSE_UERR_UNKNOWN_COMMAND`, `arg` is the subparsers entry and `value` is the unknown command.

## Output

The output functions are:

- `aparse_get_program_name(char *buffer, size_t size)`: writes the executable basename on Linux/Windows, or `"unknown"` when it cannot obtain it
- `aparse_print_usage(const aparse_result_t *)`: prints usage for the selected scope
- `aparse_print_error(const aparse_result_t *)`: prints a diagnostic for `result.user_error`
- `aparse_print_help(const aparse_result_t *, const aparse_config_t *)`: prints positionals and options in the selected scope
- `aparse_print_completion_script(const aparse_result_t *)`: prints the shell integration script selected by a completion-script request
- `aparse_print_completion(const aparse_result_t *, const char *, const aparse_config_t *)`: prints NUL-delimited completion candidates to stdout

Diagnostics use `stderr` by default. Defining `APARSE_PRINT_TO_STDOUT` before
compilation routes usage/help/error output through `stdout`. Completion scripts
and NUL-delimited candidates are always written to `stdout`. ANSI escapes are
enabled by default and can be disabled by defining `APARSE_NO_ANSI_ESCAPE`.

## Cleanup

```c
aparse_destroy_result(&result, &aparse_default_config);
```

Pass the same allocator configuration used to parse the result. Passing `NULL` selects `aparse_default_config`, and is valid for default-allocator results. `aparse_destroy_result()` releases selected subcommand nodes and child arrays, diagnostic strings, and parser-owned result storage, including both command-line token views, then zeroes the result.

Call `aparse_destroy_array(array, config)` for an `aparse_array_t` allocated by the parser or a compatible custom allocator. It frees `array->data` and zeroes the array. Do not destroy array storage separately if it is already owned and released recursively by `aparse_destroy_result()`.

Argument definitions remain borrowed. Input tokens are copied into `result.cmdline` and are released with the result.

## Example

See [example/example.c](./example/example.c) for a complete nested-command implementation demonstrating flags, count actions, append actions, positionals, subcommands, extensions, defaults, and verification callbacks.
