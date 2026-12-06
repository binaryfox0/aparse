# aparse

**aparse** is a lightweight C library for parsing command-line arguments, with support for options, flags, positionals, repeated values, defaults, custom validation, and nested subcommands.

It provides a small public API, EZ macros for common argument definitions, generated usage and help text, and clear separation between library errors and command-line errors.

> [!WARNING]
> The API is under active development and may change.

## Features

- Short and long options
- Boolean flags and count actions
- Required, optional, and repeated positional arguments
- Fixed-size and borrowed string destinations
- Integer, unsigned integer, float, and double conversion
- Nested subcommands and argument extensions
- Default values and custom value verifiers
- Configurable allocators and ANSI-free terminal output

## Build

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

Include the public header:

```c
#include <aparse/aparse.h>
```

## Quick example

```c
#include <stdbool>
#include <aparse/aparse.h>

int main(int argc, char **argv)
{
    bool verbose = false;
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
        aparse_print_error(&result);
    }

    aparse_destroy_result(&result, &aparse_default_config);
    return status == APARSE_ERR_OK ? 0 : 1;
}
```

For complete API details, see [DOCS.md](./DOCS.md).

A fuller runnable example is available in [example/example.c](./example/example.c).

## License

See [LICENSE](./LICENSE).