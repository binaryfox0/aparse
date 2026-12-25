# aparse

[English](README.md) · [Tiếng Việt](README.vi.md)

**aparse** is a small, dependency-free C11 library for parsing command-line arguments.

It supports common CLI patterns such as flags, options, positionals, repeated values, subcommands, defaults, validation, generated help, and custom allocators. The API is intentionally small and has no runtime dependencies beyond the C standard library.

## Features

- Short and long option names, plus caller-defined option prefixes
- Literal matching and `--option=value` / `--option value` forms
- Boolean flags and counted integer or unsigned flags
- Required and optional positional arguments
- Repeatable options and append-style `aparse_array_t` destinations
- Exact, minimum, maximum, and terminator-delimited value counts
- Signed integers, unsigned integers, floats, doubles, strings, and booleans
- Decimal and prefixed integer input: decimal, `0x`, `0b`, and `0o`
- Fixed-size and borrowed string destinations
- Default values
- Custom value verification callbacks
- Nested subcommands and reusable argument-list extensions
- Generated usage and help output
- Configurable help and version triggers
- Custom allocators and allocator userdata
- Windows command-line parsing in addition to Unix `argv` parsing
- ANSI output that can be disabled at build time
- Static library build and generated amalgamated header support

## Requirements

- C11 compiler
- CMake 3.10 or newer

## Build

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

Useful CMake options:

```sh
cmake -S . -B build \
  -DAPARSE_BUILD_TESTS=ON \
  -DAPARSE_BUILD_EXAMPLES=ON \
  -DAPARSE_BUILD_WITH_ASAN=ON \
  -DAPARSE_NO_ANSI_ESCAPE=ON
```

To build the library with CMake:

```sh
cmake --build build
```

## Quick start

Include the public header:

```c
#include <stdbool>
#include <aparse/aparse.h>

int main(int argc, char **argv)
{
    bool verbose = false;
    const char *name = NULL;

    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG("-q", "--verbose", &verbose,
                       "enable verbose output"),
        APARSE_EZ_STRING("-n", "--name", &name,
                         "name to use")
    };

    aparse_result_t result = {0};
    aparse_error_t status = aparse_parse_from_argv(
        argc, argv, args,
        sizeof(args) / sizeof(args[0]),
        &aparse_default_config, &result);

    if(status == APARSE_ERR_OK)
    {
        /* Parsing succeeded. */
    }
    else if(status == APARSE_ERR_USER)
    {
        if(result.user_error == APARSE_UERR_HELP)
        {
            aparse_print_usage(&result);
            aparse_print_help(&result);
        }
        else if(result.user_error == APARSE_UERR_VERSION)
        {
            aparse_print_usage(&result);
        }
        else
        {
            aparse_print_error(&result);
        }
    }
    else
    {
        /* API, specification, allocation, or internal failure. */
    }

    aparse_destroy_result(&result, &aparse_default_config);
    return status == APARSE_ERR_OK ? 0 : 1;
}
```

`argv[0]` is the executable name. Parsing begins at `argv[1]`.

## Argument types

EZ macros provide convenient definitions for the most common cases:

| Macro | Purpose |
|---|---|
| `APARSE_EZ_FLAG` | Set a `bool` to `true` |
| `APARSE_EZ_FLAG_FALSE` | Set a `bool` to `false` |
| `APARSE_EZ_COUNT` | Increment a signed integer each time a flag occurs |
| `APARSE_EZ_COUNT_UINT` | Increment an unsigned integer each time a flag occurs |
| `APARSE_EZ_STRING` | Store a borrowed `const char *` option value |
| `APARSE_EZ_INT` | Store a signed integer option value |
| `APARSE_EZ_UINT` | Store an unsigned integer option value |
| `APARSE_EZ_FLOAT` | Store a `float` option value |
| `APARSE_EZ_DOUBLE` | Store a `double` option value |
| `APARSE_EZ_POSITIONAL_STRING` | Store a borrowed positional string |
| `APARSE_EZ_POSITIONAL_INT` | Store a signed positional integer |
| `APARSE_EZ_POSITIONAL_UINT` | Store an unsigned positional integer |
| `APARSE_EZ_POSITIONAL_FLOAT` | Store a positional `float` |
| `APARSE_EZ_POSITIONAL_DOUBLE` | Store a positional `double` |
| `APARSE_EZ_SUBPARSERS` | Add a subcommand selector |
| `APARSE_EZ_SUBPARSER` | Add a subcommand and its arguments |
| `APARSE_EZ_EXTENSION` | Insert another argument array into the current scope |

The generic macros expose every public argument field:

- `APARSE_EZ_OPTION(...)`
- `APARSE_EZ_POSITIONAL(...)`

Use designated initializers for defaults, verification, terminators, and array destinations.

## Values and destinations

String destinations can be either borrowed or fixed-size:

- Pass `APARSE_STRING_UNBOUNDED` (zero) with `const char **` or `char **` storage to borrow the parsed UTF-8 token from `result.cmdline.tok`.
- Pass `sizeof(buffer)` to copy a string into a fixed `char[]` buffer.
- Use `APARSE_TYPE_UTF16_STRING` with `const uint16_t **` for a borrowed UTF-16 view, or a `uint16_t[]` buffer with `.size` set to its capacity in UTF-16 code units (including the terminator).

Every parse result also contains `result.cmdline`, which exposes both token views:
`cmdline.tok` (`char **`) and `cmdline.utf16_toks` (`uint16_t **`). Each entry
is a NUL-terminated token, and `tok_count` includes the program name. Both
views are result-owned and remain valid until `aparse_destroy_result()`. Input
tokens must be valid UTF-8.

Integer destinations use 1-, 2-, 4-, or 8-byte storage. Floats and doubles use the corresponding C types.

Repeated values and values with a non-`NONE` nargs policy use `aparse_array_t *` destinations:

```c
aparse_array_t names = {0};

const aparse_argument_t args[] = {
    {
        .kind = APARSE_ARGUMENT_OPTION,
        .type = APARSE_TYPE_STRING,
        .action = APARSE_ACTION_APPEND,
        .longopt = "--name",
        .out_val = &names,
        .help = "repeatable name"
    }
};
```

Release parser-owned array storage with `aparse_destroy_array()` or `aparse_destroy_result()` using the same allocator configuration.

## Number of values

Use `APARSE_NARGS(mode, count)` for options and positionals:

| Mode | Behavior |
|---|---|
| `APARSE_NARGS_NONE` | One value; flags consume no values |
| `EXACT, count` | Require exactly `count` values |
| `MINIMUM, count` | Require at least `count` values and consume consecutive values |
| `MAXIMUM, count` | Consume at most `count` values |
| `UNTIL, count` | Require at least `count` values and stop at a terminator |

The generic `UNTIL` policy consumes the terminator token but does not store it:

```c
{
    .kind = APARSE_ARGUMENT_OPTION,
    .type = APARSE_TYPE_STRING,
    .action = APARSE_ACTION_APPEND,
    .longopt = "--list",
    .out_val = &values,
    .nargs = APARSE_NARGS(APARSE_NARGS_UNTIL, 1),
    .terminator = "--end"
}
```

## Defaults and verification

Defaults are applied to untouched arguments at the end of successful scope parsing. `APARSE_PTR(type, value)` creates a compound-literal pointer suitable for a static or stack argument array:

```c
{
    .kind = APARSE_ARGUMENT_OPTION,
    .type = APARSE_TYPE_UINT,
    .shortopt = "-j",
    .longopt = "--jobs",
    .out_val = &jobs,
    .size = sizeof(jobs),
    .default_val = APARSE_PTR(uint32_t, 1)
}
```

A verification callback can reject a converted value:

```c
static const char *verify_mode(
    void *userdata,
    const aparse_argument_t *argument,
    const void *value)
{
    (void)userdata;
    (void)argument;

    return *(const int *)value >= 0
        ? NULL
        : "mode must not be negative";
}

/* Set .verify = { .verify_fn = verify_mode } on an argument. */
```

Verification failure is reported through `APARSE_UERR_VERIFICATION`, and `result.verification_error` receives the callback's diagnostic string.

## Subcommands

Arguments can be organized into nested command scopes:

```c
static const aparse_argument_t run_args[] = {
    APARSE_EZ_FLAG("-f", "--force", &force,
                   "force the operation")
};

static const aparse_argument_t commands[] = {
    APARSE_EZ_SUBPARSER("run", "run an operation", run_args)
};

static const aparse_argument_t args[] = {
    APARSE_EZ_SUBPARSERS("COMMAND", commands)
};
```

Selected subcommands are available in `aparse_result_t.subcommand_root.children`. Each subcommand node contains the selected argument definition and recursively selected child nodes.

`APARSE_EZ_EXTENSION(...)` splices an argument array into the enclosing scope; it does not create a subcommand boundary.

### Shell completion

An argument can provide dynamic value candidates through `completion_fn`. The
callback receives the same `userdata`, plus the argument, the current prefix, 
and an emitter for candidate strings:

```c
typedef struct {
    const char *const *values;
    size_t count;
} format_set_t;

static const char *const formats[] = {"json", "yaml"};
static format_set_t format_set = {
    formats, sizeof(formats) / sizeof(formats[0])
};
static char *format = NULL;

static bool complete_formats(
    void *userdata,
    const aparse_argument_t *arg,
    const char *prefix,
    aparse_completion_emit_fn emit,
    void *emit_userdata)
{
    const format_set_t *set = userdata;
    size_t i;

    (void)arg;
    (void)prefix;

    for(i = 0; i < set->count; i++)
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
        .verify = { .userdata = &format_set },
        .completion_fn = complete_formats
    }
};
```

The callback may generate candidates dynamically (for example, from the
filesystem or application state). Emit complete candidate values; aparse filters
them against the current prefix. Return `false` if candidate generation fails.
The callback receives `userdata`, so the same application context 
can be shared by validation and completion.

After parsing all complete words before the cursor, call
`aparse_print_completion(&result, current_word, &config)`. It discovers options
and subcommands from the parsed scope chain, including definitions inside
`APARSE_ARGUMENT_EXTENSION`, and writes NUL-delimited candidates to stdout.
Generate and activate Bash completion in the current shell with:

```bash
eval "$(myapp --completion-script=bash)"
```

For PowerShell, evaluate the generated script with:

```powershell
myapp --completion-script=powershell | Out-String | Invoke-Expression
```

On PowerShell 7.6 and newer, the script also registers a path-aware
`-NativeFallback` completer, so relative and absolute executable paths resolve
to the same application. Older PowerShell versions use the explicit command
names only. `-NativeFallback` is a single session-wide registration; set
`$env:APARSE_DISABLE_NATIVE_FALLBACK = '1'` before evaluating the script to
avoid replacing an existing fallback completer.

## Parsing APIs

### Parse `argv`

```c
aparse_error_t aparse_parse_from_argv(
    int argc,
    char *const *argv,
    const aparse_argument_t *args,
    size_t args_count,
    const aparse_config_t *config,
    aparse_result_t *result);
```

### Parse a Windows command line

```c
aparse_error_t aparse_parse_from_win32_cmdline(
    const char *cmdline,
    size_t cmdline_len,
    const aparse_argument_t *args,
    size_t args_count,
    const aparse_config_t *config,
    aparse_result_t *result);
```

The Windows parser supports quoted arguments and backslash rules used for Windows-style command lines.

## Configuration

`aparse_default_config` provides:

- `malloc`, `realloc`, and `free`
- Help: `-h` and `--help`
- Version: `-v` and `--version`
- Completion script: `--completion-script SHELL` (Bash, PowerShell)

A custom `aparse_config_t` can set its own help and version spellings, allocator callbacks, and allocator userdata. The `realloc` and `free` callbacks are required. When `malloc` is omitted, allocation falls back to `realloc(userdata, NULL, size)`.

Set a trigger member to `NULL` to disable that help or version spelling.

## Status and diagnostics

Parsing has two layers of status:

- `aparse_error_t` describes API, allocation, specification, or internal outcomes.
- `aparse_user_error_t`, stored in `result.user_error`, describes command-line and control-flow outcomes.

Notable user outcomes include:

- `APARSE_UERR_HELP`
- `APARSE_UERR_VERSION`
- `APARSE_UERR_MISSING_VALUE`
- `APARSE_UERR_INVALID_VALUE`
- `APARSE_UERR_VALUE_OVERFLOW`
- `APARSE_UERR_VALUE_UNDERFLOW`
- `APARSE_UERR_VERIFICATION`
- `APARSE_UERR_UNEXPECTED_ARGUMENT`
- `APARSE_UERR_MISSING_POSITIONAL`
- `APARSE_UERR_UNKNOWN_COMMAND`

Use:

```c
aparse_strerror(status);
aparse_user_strerror(result.user_error);
```

Output functions are available for formatted diagnostics:

```c
aparse_print_usage(&result);
aparse_print_error(&result);
aparse_print_help(&result);
```

Output goes to stderr by default. Build with `APARSE_PRINT_TO_STDOUT` to send parser output to stdout, or `APARSE_NO_ANSI_ESCAPE` to disable ANSI escape sequences.

## Lifetime and cleanup

Argument definitions are borrowed and must remain valid while the result is inspected. Input tokens are copied into `result.cmdline` and remain available until `aparse_destroy_result()` is called.

Initialize a result with `{0}` and destroy it after use:

```c
aparse_result_t result = {0};
/* parse */
aparse_destroy_result(&result, &aparse_default_config);
```

Pass the same allocator configuration used for parsing to `aparse_destroy_result()`. The result remains safe to inspect until it is destroyed.

## Example

A full runnable example is available in [`example/example.c`](example/example.c).

API reference and detailed behavior are documented in [`DOCS.md`](DOCS.md).