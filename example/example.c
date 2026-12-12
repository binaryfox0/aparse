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
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <limits.h>
#include <string.h>

#include <aparse/aparse.h>

#define ARRSZ(x) (sizeof(x) / sizeof((x)[0]))
#define STR_OR_NULL(x) ((x) ? (x) : "(null)")

/* -------------------------------------------------------------------------
 * Verification helpers (used to implement argparse-style choices).
 * ------------------------------------------------------------------------- */

typedef struct
{
    const char *const *values;
    size_t count;
    const char *error;
} choice_set_t;

static aparse_verify_result_t verify_uint_range(
        void *userdata,
        const aparse_argument_t *argument,
        const void *value)
{
    const uint32_t number = *(const uint32_t *)value;
    (void)userdata;
    (void)argument;

    if(number > 3)
        return "expected optimization level from 0 to 3";

    return NULL;
}

static aparse_verify_result_t verify_string_choice(
        void *userdata,
        const aparse_argument_t *argument,
        const void *value)
{
    const choice_set_t *choices = (const choice_set_t *)userdata;
    const char *const string = *(char *const *)value;
    size_t i;

    (void)argument;

    for(i = 0; i < choices->count; i++)
    {
        const char *candidate = choices->values[i];
        const char *a = string;
        const char *b = candidate;

        while(*a && *a == *b)
        {
            a++;
            b++;
        }

        if(*a == '\0' && *b == '\0')
            return NULL;
    }

    return choices->error;
}

static bool complete_string_choice(
        void *userdata,
        const aparse_argument_t *argument,
        const char *prefix,
        aparse_completion_emit_fn emit_fn,
        void *emit_userdata)
{
    const choice_set_t *choices = userdata;
    size_t i = 0;

    (void)argument;
    (void)prefix;

    if(!choices || !emit_fn)
        return false;

    for(i = 0; i < choices->count; i++)
    {
        if(!emit_fn(emit_userdata, choices->values[i]))
            return false;
    }

    return true;
}

static void print_string_array(const char *label, const aparse_array_t *array)
{
    size_t i;
    const char *const *items = (const char *const *)array->data;

    printf("%s:\n", label);
    for(i = 0; i < array->size; i++)
        printf("  - %s\n", STR_OR_NULL(items[i]));
}

/* Find a selected command among a node's direct children. */
static const aparse_subcommand_node_t *find_selected_subcommand(
        const aparse_subcommand_node_t *parent,
        const aparse_argument_t *command)
{
    const aparse_subcommand_node_t *children = NULL;
    size_t i = 0;

    if(!parent || !command || !parent->children.data)
        return NULL;

    children = (const aparse_subcommand_node_t *)parent->children.data;
    for(i = 0; i < parent->children.size; i++)
        if(children[i].command == command)
            return &children[i];

    return NULL;
}

static void print_help_description(
        const aparse_result_t *result,
        const aparse_argument_t *root_args,
        const aparse_argument_t *build_args)
{
    const aparse_stack_frame_t *frame;

    if(result->stack_frame_count == 0)
        return;

    frame = &result->stack[result->stack_frame_count - 1];

    /* argparse description is not currently part of aparse_argument_t.
     * Print the two descriptions used by this reference example manually.
     */
    if(frame->args == root_args)
        fprintf(stderr, "Reference CLI for testing aparse features.\n");
    else if(frame->args == build_args)
        fprintf(stderr, "Build the project using the selected configuration.\n");
}


static bool example_parse_size(const char *text, size_t *value)
{
    const unsigned char *p = NULL;
    size_t parsed = 0;
    size_t digit = 0;

    if(!text || !*text || !value)
        return false;

    p = (const unsigned char *)text;
    while(*p != '\0')
    {
        if(*p < '0' || *p > '9')
            return false;

        digit = (size_t)(*p - (unsigned char)'0');
        if(parsed > (SIZE_MAX - digit) / 10u)
            return false;

        parsed = parsed * 10u + digit;
        ++p;
    }

    *value = parsed;
    return true;
}

static int example_handle_completion(
        int argc,
        char **argv,
        const aparse_argument_t *args,
        size_t args_count,
        const aparse_config_t *config)
{
    char *const *words = NULL;
    const char *current_word = NULL;
    size_t current_index = 0;
    size_t cursor_offset = 0;
    size_t word_count = 0;
    int parse_argc = 0;
    aparse_error_t rc = APARSE_ERR_OK;
    aparse_result_t result = {0};

    /*
     * Bash __complete protocol:
     * argv[1] = __complete
     * argv[2] = bash
     * argv[3] = COMP_CWORD
     * argv[4] = COMP_POINT
     * argv[5] = COMP_LINE
     * argv[6] = COMP_WORDBREAKS
     * argv[7...] = COMP_WORDS
     */
    if(argc < 8 || strcmp(argv[2], "bash") != 0 ||
       !example_parse_size(argv[3], &current_index) ||
       !example_parse_size(argv[4], &cursor_offset))
        return 0;

    if(cursor_offset > strlen(argv[5]))
        return 0;

    word_count = (size_t)(argc - 7);
    if(current_index == 0 || current_index >= word_count ||
       current_index > (size_t)INT_MAX)
        return 0;

    words = &argv[7];
    current_word = words[current_index];
    parse_argc = (int)current_index;

    /* Parse only complete words; the current word is the completion prefix. */
    rc = aparse_parse_from_argv(
            parse_argc,
            words,
            args,
            args_count,
            config,
            &result);

    if(rc == APARSE_ERR_OK || rc == APARSE_ERR_USER)
        aparse_print_completion(&result, current_word, config);

    aparse_destroy_result(&result, config);

    return ferror(stdout) ? 1 : 0;
}

int main(int argc, char **argv)
{
    /* Root options. */
    uint32_t verbosity = 0;
    bool quiet = false;
    char *config_file = NULL;
    char *color = NULL;
    bool debug = false;
    bool release = false;

    /* Shared build-command options. */
    bool no_color = false;

    /* build */
    char *source = NULL;
    char *output = NULL;
    uint32_t jobs = 1;
    uint32_t optimization = 2;
    bool fast_math = false;
    bool warnings_as_errors = false;
    aparse_array_t definitions = {0};
    aparse_array_t include_dirs = {0};
    aparse_array_t features = {0};

    /* clean */
    bool clean_all = false;
    bool clean_dry_run = false;

    /* network list */
    bool network_all = false;
    char *network_format = NULL;
    uint32_t network_limit = 0;

    /* network add */
    char *interface_name_add = NULL;
    char *address = NULL;
    uint32_t prefix = 24;
    char *gateway = NULL;
    bool enabled = false;

    /* network remove */
    char *interface_name_remove = NULL;
    bool force = false;

    /* service list */
    bool service_running = false;
    char *service_list_format = NULL;

    /* service start / stop */
    char *service_name_start = NULL;
    char *service_name_stop = NULL;
    double start_timeout = 30.0;
    double stop_timeout = 30.0;
    bool wait = false;

    static const char *const color_values[] = {"auto", "always", "never"};
    static const char *const network_formats[] = {"table", "json", "yaml"};
    static const char *const service_formats[] = {"table", "json"};
    static const char *const optimization_values[] = {"0", "1", "2", "3"};
    static choice_set_t optimization_choices = {
        optimization_values, ARRSZ(optimization_values),
        "expected optimization level from 0 to 3"
    };
    static choice_set_t color_choices = {
        color_values, ARRSZ(color_values),
        "expected color policy: auto, always, or never"
    };
    static choice_set_t network_format_choices = {
        network_formats, ARRSZ(network_formats),
        "expected format: table, json, or yaml"
    };
    static choice_set_t service_format_choices = {
        service_formats, ARRSZ(service_formats),
        "expected format: table or json"
    };

    /* ---------------------------------------------------------------------
     * build arguments
     * --------------------------------------------------------------------- */

    const aparse_argument_t extension_args[] = 
    {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .action = APARSE_ACTION_APPEND,
            .longopt = "--define",
            .metavar = "KEY=VALUE",
            .out_val = &definitions,
            .help = "Add a build definition (repeatable)"
        },
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .action = APARSE_ACTION_APPEND,
            .longopt = "--include",
            .metavar = "DIR",
            .out_val = &include_dirs,
            .help = "Add an include directory (repeatable)"
        },
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--feature",
            .metavar = "NAME",
            .out_val = &features,
            .nargs = APARSE_NARGS(APARSE_NARGS_MINIMUM, 1),
            .help = "Enable one or more features"
        }
    };

    const aparse_argument_t build_args[] = 
    {
        APARSE_EZ_COUNT_UINT(
            "-v", "--verbose", &verbosity,
            "Increase verbosity"),
        APARSE_EZ_FLAG(
            "-q", "--quiet", &quiet,
            "Suppress non-error output"),
        APARSE_EZ_FLAG(
            NULL, "--no-color", &no_color,
            "Disable colored output"),

        APARSE_EZ_POSITIONAL_STRING(
            "SOURCE", &source,
            "Source directory"),

        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .shortopt = "-o",
            .longopt = "--output",
            .metavar = "DIR",
            .out_val = &output,
            .size = APARSE_STRING_UNBOUNDED,
            .default_val = APARSE_PTR(const char *, "build"),
            .help = "Output directory"
        },
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_UINT,
            .shortopt = "-j",
            .longopt = "--jobs",
            .metavar = "N",
            .out_val = &jobs,
            .size = sizeof(jobs),
            .default_val = APARSE_PTR(uint32_t, 1),
            .help = "Number of parallel jobs"
        },
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_UINT,
            .longopt = "--optimization",
            .metavar = "LEVEL",
            .out_val = &optimization,
            .size = sizeof(optimization),
            .default_val = APARSE_PTR(uint32_t, 2),
            .verify = {
                .verify_fn = verify_uint_range,
                .userdata = &optimization_choices
            },
            .completion_fn = complete_string_choice,
            .help = "Optimization level (0-3)"
        },
        APARSE_EZ_FLAG(
            NULL, "--fast-math", &fast_math,
            "Enable fast floating-point math"),
        APARSE_EZ_FLAG(
            NULL, "--warnings-as-errors", &warnings_as_errors,
            "Treat warnings as errors"),
        APARSE_EZ_EXTENSION(extension_args)
    };

    /* ---------------------------------------------------------------------
     * clean arguments
     * --------------------------------------------------------------------- */

    const aparse_argument_t clean_args[] = {
        APARSE_EZ_FLAG(NULL, "--all", &clean_all,
                "Remove all generated files"),
        APARSE_EZ_FLAG(NULL, "--dry-run", &clean_dry_run,
                "Show what would be removed")
    };

    /* ---------------------------------------------------------------------
     * network arguments and nested commands
     * --------------------------------------------------------------------- */

    const aparse_argument_t network_list_args[] = {
        APARSE_EZ_FLAG("-a", "--all", &network_all,
                "Include inactive interfaces"),
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--format",
            .metavar = "FORMAT",
            .out_val = &network_format,
            .size = APARSE_STRING_UNBOUNDED,
            .default_val = APARSE_PTR(const char *, "table"),
            .verify = {
                .verify_fn = verify_string_choice,
                .userdata = &network_format_choices
            },
            .completion_fn = complete_string_choice,
            .help = "Output format"
        },
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_UINT,
            .longopt = "--limit",
            .metavar = "N",
            .out_val = &network_limit,
            .size = sizeof(network_limit),
            .help = "Maximum number of results (0 means unlimited)"
        }
    };

    const aparse_argument_t network_add_args[] = {
        APARSE_EZ_POSITIONAL_STRING("NAME", &interface_name_add,
                "Interface name"),
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--address",
            .metavar = "IP",
            .out_val = &address,
            .size = APARSE_STRING_UNBOUNDED,
            .help = "IP address"
            /* argparse required=True is not represented in the current API. */
        },
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_UINT,
            .longopt = "--prefix",
            .metavar = "BITS",
            .out_val = &prefix,
            .size = sizeof(prefix),
            .default_val = APARSE_PTR(uint32_t, 24),
            .help = "Network prefix length"
        },
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--gateway",
            .metavar = "IP",
            .out_val = &gateway,
            .size = APARSE_STRING_UNBOUNDED,
            .help = "Default gateway"
        },
        APARSE_EZ_FLAG(NULL, "--enabled", &enabled,
                "Enable the interface immediately")
    };

    const aparse_argument_t network_remove_args[] = {
        APARSE_EZ_POSITIONAL_STRING("NAME", &interface_name_remove,
                "Interface name"),
        APARSE_EZ_FLAG("-f", "--force", &force,
                "Force removal")
    };
    
    const aparse_argument_t network_commands[] = {
        APARSE_EZ_SUBPARSER("list", "List network interfaces", network_list_args),
        APARSE_EZ_SUBPARSER("add", "Add a network interface", network_add_args),
        APARSE_EZ_SUBPARSER("remove", "Remove a network interface", network_remove_args)
    };

    const aparse_argument_t network_args[] = {
        APARSE_EZ_SUBPARSERS("COMMAND", network_commands)
    };

    /* ---------------------------------------------------------------------
     * service arguments and nested commands
     * --------------------------------------------------------------------- */

    const aparse_argument_t service_list_args[] = {
        APARSE_EZ_FLAG(NULL, "--running", &service_running,
                "Show only running services"),
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--format",
            .metavar = "FORMAT",
            .out_val = &service_list_format,
            .size = APARSE_STRING_UNBOUNDED,
            .default_val = APARSE_PTR(const char *, "table"),
            .verify = {
                .verify_fn = verify_string_choice,
                .userdata = &service_format_choices
            },
            .completion_fn = complete_string_choice,
            .help = "Output format"
        }
    };

    const aparse_argument_t service_start_args[] = {
        APARSE_EZ_POSITIONAL_STRING("NAME", &service_name_start,
                "Service name"),
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_DOUBLE,
            .longopt = "--timeout",
            .metavar = "SECONDS",
            .out_val = &start_timeout,
            .size = sizeof(start_timeout),
            .default_val = APARSE_PTR(double, 30.0),
            .help = "Startup timeout"
        },
        APARSE_EZ_FLAG(NULL, "--wait", &wait,
                "Wait until the service is ready")
    };

    const aparse_argument_t service_stop_args[] = {
        APARSE_EZ_POSITIONAL_STRING("NAME", &service_name_stop,
                "Service name"),
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_DOUBLE,
            .longopt = "--timeout",
            .metavar = "SECONDS",
            .out_val = &stop_timeout,
            .size = sizeof(stop_timeout),
            .default_val = APARSE_PTR(double, 30.0),
            .help = "Shutdown timeout"
        }
    };

    const aparse_argument_t service_commands[] = {
        APARSE_EZ_SUBPARSER("list", "List services", service_list_args),
        APARSE_EZ_SUBPARSER("start", "Start a service", service_start_args),
        APARSE_EZ_SUBPARSER("stop", "Stop a service", service_stop_args)
    };
    
    const aparse_argument_t service_args[] = {
        APARSE_EZ_SUBPARSERS("COMMAND", service_commands)
    };

    /* ---------------------------------------------------------------------
     * Root command tree
     * --------------------------------------------------------------------- */

    const aparse_argument_t commands[] = {
        APARSE_EZ_SUBPARSER("build", "Build the project", build_args),
        APARSE_EZ_SUBPARSER("clean", "Clean build artifacts", clean_args),
        APARSE_EZ_SUBPARSER("network", "Manage network configuration", network_args),
        APARSE_EZ_SUBPARSER("service", "Manage system services", service_args)
    };

    const aparse_argument_t args[] = {
        APARSE_EZ_COUNT_UINT("-v", "--verbose", &verbosity,
                "Increase verbosity"),
        APARSE_EZ_FLAG("-q", "--quiet", &quiet,
                "Suppress output"),
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--config",
            .metavar = "FILE",
            .out_val = &config_file,
            .size = APARSE_STRING_UNBOUNDED,
            .help = "Configuration file"
        },
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--color",
            .metavar = "WHEN",
            .out_val = &color,
            .size = APARSE_STRING_UNBOUNDED,
            .default_val = APARSE_PTR(const char *, "auto"),
            .verify = {
                .verify_fn = verify_string_choice,
                .userdata = &color_choices
            },
            .completion_fn = complete_string_choice,
            .help = "Color output policy"
        },
        /* argparse add_argument_group("Root options"): named help groups
         * are not currently represented by aparse_argument_t.
         */
        APARSE_EZ_FLAG(NULL, "--debug", &debug,
                "Enable debug mode"),
        APARSE_EZ_FLAG(NULL, "--release", &release,
                "Enable release mode"),
        /* required=True subparsers are represented by the command
         * container / missing-command validation in the parser. */
        APARSE_EZ_SUBPARSERS("COMMAND", commands)
    };

    aparse_error_t rc;
    aparse_result_t result = {0};
    aparse_config_t config = aparse_default_config;
    const aparse_subcommand_node_t *selected = NULL;
    int exit_code = 0;

    /* argparse action="version". The library reports VERSION; the app prints. */
    config.builtin_actions[APARSE_BUILTIN_ACTION_VERSION].shortopt = NULL;
    config.builtin_actions[APARSE_BUILTIN_ACTION_VERSION].longopt = "--version";

    /* argparse options not currently exposed by the aparse API:
     * - allow_abbrev: no configuration switch (this example expects exact matches).
     * - HelpFormatter / ArgumentDefaultsHelpFormatter / RawDescriptionHelpFormatter:
     *   no formatter-class setting. Descriptions are printed manually below.
     * - add_argument_group: no named help-group field.
     * - mutually_exclusive_group: --debug and --release are independent flags.
     */

    if(argc > 1 && strcmp(argv[1], "__complete") == 0)
        return example_handle_completion(
                argc, argv, args, ARRSZ(args), &config);

    rc = aparse_parse_from_argv(
        argc, argv,
        args, ARRSZ(args),
        &config, &result);

    if(rc == APARSE_ERR_USER && 
            result.user_error == APARSE_UERR_BUILTIN_ACTION &&
            result.builtin_action == APARSE_BUILTIN_ACTION_HELP)
    {
        aparse_print_usage(&result);
        fputc('\n', stderr);
        print_help_description(&result, args, build_args);
        fputc('\n', stderr);
        aparse_print_help(&result, &config);
    }
    else if(rc == APARSE_ERR_USER &&
            result.user_error == APARSE_UERR_BUILTIN_ACTION &&
            result.builtin_action == APARSE_BUILTIN_ACTION_VERSION)
    {
        puts("aparse-demo 1.0.0");
    }
    else if(rc == APARSE_ERR_USER &&
            result.user_error == APARSE_UERR_BUILTIN_ACTION &&
            result.builtin_action == APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
    {
        aparse_print_completion_script(&result);
    }
    else if(rc != APARSE_ERR_OK)
    {
        if(rc == APARSE_ERR_USER)
            aparse_print_error(&result);
        else
            fprintf(stderr, "error: %s\n", aparse_strerror(rc));
    }
    else
    {
        printf("Parsed arguments:\n");
        printf("  verbose: %u\n", (unsigned int)verbosity);
        printf("  quiet: %s\n", quiet ? "true" : "false");
        printf("  config: %s\n", STR_OR_NULL(config_file));
        printf("  color: %s\n", STR_OR_NULL(color));
        printf("  debug: %s\n", debug ? "true" : "false");
        printf("  release: %s\n", release ? "true" : "false");

        /* argparse mutually_exclusive_group is not represented in the
         * current aparse API. --debug and --release are therefore independent.
         */

        selected = find_selected_subcommand(&result.subcommand_root, &commands[0]);
        if(selected)
        {
            printf("  command: build\n");
            printf("  source: %s\n", STR_OR_NULL(source));
            printf("  output: %s\n", STR_OR_NULL(output));
            printf("  jobs: %u\n", (unsigned int)jobs);
            printf("  optimization: %u\n", (unsigned int)optimization);
            printf("  fast_math: %s\n", fast_math ? "true" : "false");
            printf("  warnings_as_errors: %s\n", warnings_as_errors ? "true" : "false");
            printf("  no_color: %s\n", no_color ? "true" : "false");
            print_string_array("  definitions", &definitions);
            print_string_array("  include_dirs", &include_dirs);
            print_string_array("  features", &features);
        }
        else if((selected = find_selected_subcommand(
                        &result.subcommand_root, &commands[1])))
        {
            printf("  command: clean\n");
            printf("  all: %s\n", clean_all ? "true" : "false");
            printf("  dry_run: %s\n", clean_dry_run ? "true" : "false");
        }
        else if((selected = find_selected_subcommand(
                        &result.subcommand_root, &commands[2])))
        {
            const aparse_subcommand_node_t *sub = NULL;
            printf("  command: network\n");

            sub = find_selected_subcommand(selected, &network_commands[0]);
            if(sub)
            {
                printf("  network_command: list\n");
                printf("  all: %s\n", network_all ? "true" : "false");
                printf("  format: %s\n", STR_OR_NULL(network_format));
                printf("  limit: %u\n", (unsigned int)network_limit);
            }
            else if((sub = find_selected_subcommand(selected, &network_commands[1])))
            {
                printf("  network_command: add\n");
                printf("  name: %s\n", STR_OR_NULL(interface_name_add));
                printf("  address: %s\n", STR_OR_NULL(address));
                printf("  prefix: %u\n", (unsigned int)prefix);
                printf("  gateway: %s\n", STR_OR_NULL(gateway));
                printf("  enabled: %s\n", enabled ? "true" : "false");
            }
            else if((sub = find_selected_subcommand(selected, &network_commands[2])))
            {
                printf("  network_command: remove\n");
                printf("  name: %s\n", STR_OR_NULL(interface_name_remove));
                printf("  force: %s\n", force ? "true" : "false");
            }
        }
        else if((selected = find_selected_subcommand(
                        &result.subcommand_root, &commands[3])))
        {
            const aparse_subcommand_node_t *sub = NULL;
            printf("  command: service\n");

            sub = find_selected_subcommand(selected, &service_commands[0]);
            if(sub)
            {
                printf("  service_command: list\n");
                printf("  running: %s\n", service_running ? "true" : "false");
                printf("  format: %s\n", STR_OR_NULL(service_list_format));
            }
            else if((sub = find_selected_subcommand(selected, &service_commands[1])))
            {
                printf("  service_command: start\n");
                printf("  name: %s\n", STR_OR_NULL(service_name_start));
                printf("  timeout: %.2f\n", start_timeout);
                printf("  wait: %s\n", wait ? "true" : "false");
            }
            else if((sub = find_selected_subcommand(selected, &service_commands[2])))
            {
                printf("  service_command: stop\n");
                printf("  name: %s\n", STR_OR_NULL(service_name_stop));
                printf("  timeout: %.2f\n", stop_timeout);
            }
        }
    }

    exit_code = rc == APARSE_ERR_OK ||
        (rc == APARSE_ERR_USER &&
         result.user_error == APARSE_UERR_BUILTIN_ACTION) ? 0 : 1;

    aparse_destroy_array(&features, &config);
    aparse_destroy_array(&include_dirs, &config);
    aparse_destroy_array(&definitions, &config);
    aparse_destroy_result(&result, &config);

    return exit_code;
}
