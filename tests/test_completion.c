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

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <aparse/aparse.h>
#include "aparse_internal.h"
#include "greatest.h"


typedef struct
{
    const char *const *values;
    size_t count;
} test_completion_set_t;

static bool test_completion_emit_set(
        void *userdata,
        const aparse_argument_t *arg,
        const char *prefix,
        aparse_completion_emit_fn emit_fn,
        void *emit_userdata)
{
    const test_completion_set_t *values = userdata;
    size_t i = 0;

    (void)arg;
    (void)prefix;

    if(!values || !emit_fn)
        return false;

    for(i = 0; i < values->count; i++)
    {
        if(!emit_fn(emit_userdata, values->values[i]))
            return false;
    }

    return true;
}

TEST test_completion_script_separate_value(void)
{
    char *argv[] = {(char *)"test-app", (char *)"--completion-script", (char *)"bash"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    rc = aparse_parse_from_argv(
            (int)(sizeof(argv) / sizeof(argv[0])),
            argv,
            NULL,
            0,
            &aparse_default_config,
            &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_BUILTIN_ACTION, result.user_error);
    ASSERT_EQ(APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT, result.builtin_action);
    ASSERT_EQ(APARSE_COMPLETION_BASH, result.completion_kind);
    ASSERT_STR_EQ("test-app", result.program);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_completion_script_inline_value(void)
{
    char *argv[] = {(char *)"test-app", (char *)"--completion-script=bash"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    rc = aparse_parse_from_argv(
            (int)(sizeof(argv) / sizeof(argv[0])),
            argv,
            NULL,
            0,
            &aparse_default_config,
            &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT, result.builtin_action);
    ASSERT_EQ(APARSE_COMPLETION_BASH, result.completion_kind);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_completion_script_missing_value_uses_builtin_marker(void)
{
    char *argv[] = {(char *)"test-app", (char *)"--completion-script"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    rc = aparse_parse_from_argv(
            (int)(sizeof(argv) / sizeof(argv[0])),
            argv,
            NULL,
            0,
            &aparse_default_config,
            &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_MISSING_VALUE, result.user_error);
    ASSERT_EQ((uintptr_t)APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT + 1u,
            (uintptr_t)result.arg);
    ASSERT_STR_EQ("--completion-script", result.builtin_action_name);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_completion_script_invalid_value_uses_builtin_marker(void)
{
    char *argv[] = {
        (char *)"test-app",
        (char *)"--completion-script",
        (char *)"fish"
    };
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    rc = aparse_parse_from_argv(
            (int)(sizeof(argv) / sizeof(argv[0])),
            argv,
            NULL,
            0,
            &aparse_default_config,
            &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_VERIFICATION, result.user_error);
    ASSERT_EQ((uintptr_t)APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT + 1u,
            (uintptr_t)result.arg);
    ASSERT_STR_EQ("fish", result.value);
    ASSERT_STR_EQ("--completion-script", result.builtin_action_name);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}


static bool test_completion_file_contains(FILE *file, const char *expected)
{
    char candidate[128] = {0};
    size_t length = 0;
    int ch = 0;

    if(!file || !expected)
        return false;

    rewind(file);

    while((ch = fgetc(file)) != EOF)
    {
        if(ch == '\0')
        {
            candidate[length] = '\0';
            if(strcmp(candidate, expected) == 0)
                return true;

            length = 0;
            continue;
        }

        if(length + 1 >= sizeof(candidate))
            return false;

        candidate[length++] = (char)ch;
    }

    return false;
}

TEST test_completion_uses_argument_definitions_and_extensions(void)
{
    static const char *const mode_values[] = {"json", "yaml"};
    static test_completion_set_t mode_completion = {
        mode_values, sizeof(mode_values) / sizeof(mode_values[0])
    };
    char *mode = NULL;
    bool root_flag = false;
    bool child_flag = false;
    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--mode",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .verify = { .userdata = &mode_completion },
            .completion_fn = test_completion_emit_set
        }
    };
    const aparse_argument_t child_args[] = {
        {
            .kind = APARSE_ARGUMENT_FLAG,
            .type = APARSE_TYPE_BOOL,
            .action = APARSE_ACTION_STORE_TRUE,
            .longopt = "--child-only",
            .out_val = &child_flag,
            .size = sizeof(child_flag)
        }
    };
    const aparse_argument_t commands[] = {
        {
            .kind = APARSE_ARGUMENT_SUBPARSER,
            .longopt = "build",
            .children = child_args,
            .children_count = sizeof(child_args) / sizeof(child_args[0])
        }
    };
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = extension_args,
            .children_count = sizeof(extension_args) / sizeof(extension_args[0])
        },
        {
            .kind = APARSE_ARGUMENT_FLAG,
            .type = APARSE_TYPE_BOOL,
            .action = APARSE_ACTION_STORE_TRUE,
            .longopt = "--root-only",
            .out_val = &root_flag,
            .size = sizeof(root_flag)
        },
        {
            .kind = APARSE_ARGUMENT_SUBPARSERS,
            .children = commands,
            .children_count = sizeof(commands) / sizeof(commands[0])
        }
    };
    char *argv[] = {(char *)"test-app", (char *)"build"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    FILE *file = NULL;

    rc = aparse_parse_from_argv(
            2, argv, args, sizeof(args) / sizeof(args[0]),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, rc);
    ASSERT_EQ(2, result.stack_frame_count);

    file = tmpfile();
    ASSERT(file != NULL);

    aparse__print_completion_to_file(
            file, &result, "--", &aparse_default_config);

    ASSERT(test_completion_file_contains(file, "--child-only"));
    ASSERT(test_completion_file_contains(file, "--root-only"));
    ASSERT(!test_completion_file_contains(file, "build"));

    fclose(file);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_completion_callback_from_extension(void)
{
    static const char *const mode_values[] = {"json", "yaml"};
    static test_completion_set_t mode_completion = {
        mode_values, sizeof(mode_values) / sizeof(mode_values[0])
    };
    char *mode = NULL;
    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--mode",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .verify = { .userdata = &mode_completion },
            .completion_fn = test_completion_emit_set
        }
    };
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = extension_args,
            .children_count = sizeof(extension_args) / sizeof(extension_args[0])
        }
    };
    char *argv[] = {(char *)"test-app", (char *)"--mode"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    FILE *file = NULL;

    rc = aparse_parse_from_argv(
            2, argv, args, sizeof(args) / sizeof(args[0]),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_MISSING_VALUE, result.user_error);

    file = tmpfile();
    ASSERT(file != NULL);

    aparse__print_completion_to_file(
            file, &result, "y", &aparse_default_config);

    ASSERT(test_completion_file_contains(file, "yaml"));
    ASSERT(!test_completion_file_contains(file, "json"));

    fclose(file);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_completion_supports_nested_extensions(void)
{
    static const char *const values[] = {"json", "yaml"};
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };
    char *mode = NULL;
    const aparse_argument_t nested_args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--nested-mode",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .verify = { .userdata = &completion },
            .completion_fn = test_completion_emit_set
        }
    };
    const aparse_argument_t inner_extension[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = nested_args,
            .children_count = sizeof(nested_args) / sizeof(nested_args[0])
        }
    };
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = inner_extension,
            .children_count = sizeof(inner_extension) / sizeof(inner_extension[0])
        }
    };
    char *argv[] = {(char *)"test-app", (char *)"--nested-mode"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    FILE *file = NULL;

    rc = aparse_parse_from_argv(
            2, argv, args, sizeof(args) / sizeof(args[0]),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_MISSING_VALUE, result.user_error);

    file = tmpfile();
    ASSERT(file != NULL);

    aparse__print_completion_to_file(
            file, &result, "y", &aparse_default_config);

    ASSERT(test_completion_file_contains(file, "yaml"));
    ASSERT(!test_completion_file_contains(file, "json"));

    fclose(file);
    aparse_destroy_result(&result, &aparse_default_config);

    /* Nested extensions also expose their option spellings and attached values. */
    rc = aparse_parse_from_argv(
            1, argv, args, sizeof(args) / sizeof(args[0]),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, rc);

    file = tmpfile();
    ASSERT(file != NULL);

    aparse__print_completion_to_file(
            file, &result, "--nested", &aparse_default_config);

    ASSERT(test_completion_file_contains(file, "--nested-mode"));

    fclose(file);
    file = tmpfile();
    ASSERT(file != NULL);

    aparse__print_completion_to_file(
            file, &result, "--nested-mode=y", &aparse_default_config);

    ASSERT(test_completion_file_contains(file, "--nested-mode=yaml"));
    ASSERT(!test_completion_file_contains(file, "--nested-mode=json"));

    fclose(file);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_completion_positional_callback_from_extension(void)
{
    static const char *const values[] = {"debug", "release"};
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };
    char *mode = NULL;
    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_STRING,
            .metavar = "MODE",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .verify = { .userdata = &completion },
            .completion_fn = test_completion_emit_set
        }
    };
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = extension_args,
            .children_count = sizeof(extension_args) / sizeof(extension_args[0])
        }
    };
    char *argv[] = {(char *)"test-app"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    FILE *file = NULL;

    rc = aparse_parse_from_argv(
            1, argv, args, sizeof(args) / sizeof(args[0]),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_MISSING_POSITIONAL, result.user_error);
    ASSERT(result.arg == &extension_args[0]);

    file = tmpfile();
    ASSERT(file != NULL);

    aparse__print_completion_to_file(
            file, &result, "rel", &aparse_default_config);

    ASSERT(test_completion_file_contains(file, "release"));
    ASSERT(!test_completion_file_contains(file, "debug"));

    fclose(file);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_completion_subcommands_are_discovered_from_scope(void)
{
    const aparse_argument_t commands[] = {
        {
            .kind = APARSE_ARGUMENT_SUBPARSER,
            .longopt = "build"
        },
        {
            .kind = APARSE_ARGUMENT_SUBPARSER,
            .longopt = "clean"
        }
    };
    const aparse_argument_t subparser_args[] = {
        {
            .kind = APARSE_ARGUMENT_SUBPARSERS,
            .children = commands,
            .children_count = sizeof(commands) / sizeof(commands[0])
        }
    };
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = subparser_args,
            .children_count = sizeof(subparser_args) / sizeof(subparser_args[0])
        }
    };
    char *argv[] = {(char *)"test-app"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    FILE *file = NULL;

    rc = aparse_parse_from_argv(
            1, argv, args, sizeof(args) / sizeof(args[0]),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_MISSING_POSITIONAL, result.user_error);
    ASSERT_EQ(1, result.stack_frame_count);

    file = tmpfile();
    ASSERT(file != NULL);

    aparse__print_completion_to_file(
            file, &result, "b", &aparse_default_config);

    ASSERT(test_completion_file_contains(file, "build"));
    ASSERT(!test_completion_file_contains(file, "clean"));

    fclose(file);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}


TEST test_completion_attached_callback_from_extension(void)
{
    static const char *const mode_values[] = {"json", "yaml"};
    static test_completion_set_t mode_completion = {
        mode_values, sizeof(mode_values) / sizeof(mode_values[0])
    };
    char *mode = NULL;
    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--mode",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .verify = { .userdata = &mode_completion },
            .completion_fn = test_completion_emit_set
        }
    };
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = extension_args,
            .children_count = sizeof(extension_args) / sizeof(extension_args[0])
        }
    };
    char *argv[] = {(char *)"test-app"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    FILE *file = NULL;

    rc = aparse_parse_from_argv(
            1, argv, args, sizeof(args) / sizeof(args[0]),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, rc);

    file = tmpfile();
    ASSERT(file != NULL);

    aparse__print_completion_to_file(
            file, &result, "--mode=y", &aparse_default_config);

    ASSERT(test_completion_file_contains(file, "--mode=yaml"));
    ASSERT(!test_completion_file_contains(file, "--mode=json"));

    fclose(file);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_completion_script_action_suggests_bash(void)
{
    char *argv[] = {(char *)"test-app", (char *)"--completion-script"};
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    FILE *file = NULL;

    rc = aparse_parse_from_argv(
            2, argv, NULL, 0, &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_MISSING_VALUE, result.user_error);

    file = tmpfile();
    ASSERT(file != NULL);

    aparse__print_completion_to_file(
            file, &result, "b", &aparse_default_config);

    ASSERT(test_completion_file_contains(file, "bash"));

    fclose(file);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

SUITE(test_completion_suite)
{
    RUN_TEST(test_completion_script_separate_value);
    RUN_TEST(test_completion_script_inline_value);
    RUN_TEST(test_completion_script_missing_value_uses_builtin_marker);
    RUN_TEST(test_completion_script_invalid_value_uses_builtin_marker);
    RUN_TEST(test_completion_uses_argument_definitions_and_extensions);
    RUN_TEST(test_completion_callback_from_extension);
    RUN_TEST(test_completion_supports_nested_extensions);
    RUN_TEST(test_completion_positional_callback_from_extension);
    RUN_TEST(test_completion_subcommands_are_discovered_from_scope);
    RUN_TEST(test_completion_attached_callback_from_extension);
    RUN_TEST(test_completion_script_action_suggests_bash);
}
