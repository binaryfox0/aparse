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

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>

#define TEST_DUP _dup
#define TEST_DUP2 _dup2
#define TEST_CLOSE _close
#define TEST_FILENO _fileno
#define TEST_STDOUT_FILENO 1
#else
#include <unistd.h>

#define TEST_DUP dup
#define TEST_DUP2 dup2
#define TEST_CLOSE close
#define TEST_FILENO fileno
#define TEST_STDOUT_FILENO STDOUT_FILENO
#endif

#include <aparse/aparse.h>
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


static size_t test_completion_file_index(FILE *file, const char *expected)
{
    char candidate[128] = {0};
    size_t length = 0;
    size_t index = 0;
    int ch = 0;

    if(!file || !expected)
        return SIZE_MAX;

    rewind(file);

    while((ch = fgetc(file)) != EOF)
    {
        if(ch == '\0')
        {
            candidate[length] = '\0';

            if(strcmp(candidate, expected) == 0)
                return index;

            length = 0;
            index++;
            continue;
        }

        if(length + 1 >= sizeof(candidate))
            return SIZE_MAX;

        candidate[length++] = (char)ch;
    }

    return SIZE_MAX;
}


/*
 * Redirect stdout to the supplied temporary file.
 *
 * The original stdout file descriptor is duplicated so it can be restored
 * after completion output has been generated.
 */
static bool test_stdout_redirect(FILE *file, int *saved_stdout)
{
    int stdout_copy = -1;

    if(!file || !saved_stdout)
        return false;

    *saved_stdout = -1;

    if(fflush(stdout) != 0)
        return false;

    stdout_copy = TEST_DUP(TEST_STDOUT_FILENO);
    if(stdout_copy < 0)
        return false;

    if(TEST_DUP2(TEST_FILENO(file), TEST_STDOUT_FILENO) < 0)
    {
        TEST_CLOSE(stdout_copy);
        return false;
    }

    clearerr(stdout);

    *saved_stdout = stdout_copy;

    return true;
}


/*
 * Restore stdout to its original file descriptor.
 */
static bool test_stdout_restore(int saved_stdout)
{
    bool success = true;

    if(saved_stdout < 0)
        return false;

    if(fflush(stdout) != 0)
        success = false;

    if(TEST_DUP2(saved_stdout, TEST_STDOUT_FILENO) < 0)
        success = false;

    if(TEST_CLOSE(saved_stdout) < 0)
        success = false;

    clearerr(stdout);

    return success;
}


/*
 * Execute the public completion printer while capturing stdout.
 */
static bool test_completion_print_result(
        FILE *file,
        const aparse_argument_t *args,
        size_t args_count,
        const aparse_result_t *result)
{
    int saved_stdout = -1;
    bool success = false;

    if(!test_stdout_redirect(file, &saved_stdout))
        return false;

    aparse_print_completion(
            args,
            args_count,
            result,
            &aparse_default_config);

    success = test_stdout_restore(saved_stdout);

    return success;
}


static bool test_completion_print_script(FILE *file, const aparse_result_t *result)
{
    int saved_stdout = -1;

    if(!test_stdout_redirect(file, &saved_stdout))
        return false;

    aparse_print_completion_script(result);
    return test_stdout_restore(saved_stdout);
}


/*
 * Build and execute a builtin __complete request.
 *
 * The supplied words represent the shell's current command-line words.
 * current_word identifies the word currently being completed.
 *
 * The generated request follows the same protocol used by
 * test_completion_recommends_subcommands_for_builtin_request().
 */
#define TEST_COMPLETION_MAX_WORDS 8
#define TEST_COMPLETION_LINE_SIZE 512

static bool test_completion_print(
        FILE *file,
        const aparse_argument_t *args,
        size_t args_count,
        const char *const *words,
        size_t words_count,
        size_t current_word)
{
    char *argv[7 + TEST_COMPLETION_MAX_WORDS] = {0};
    char current_word_index[16] = {0};
    char line[TEST_COMPLETION_LINE_SIZE] = {0};
    size_t line_length = 0;
    size_t word_length = 0;
    size_t i = 0;
    int argc = 0;
    int written = 0;
    aparse_result_t completion_result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    bool success = false;

    if(!file || !words || words_count == 0 ||
       words_count > TEST_COMPLETION_MAX_WORDS ||
       current_word >= words_count)
    {
        return false;
    }

    written = snprintf(
            current_word_index,
            sizeof(current_word_index),
            "%zu",
            current_word);

    if(written < 0 || (size_t)written >= sizeof(current_word_index))
        goto cleanup;

    /*
     * Build the shell completion request.
     */
    argv[0] = (char *)"test-app";
    argv[1] = (char *)"__complete";
    argv[2] = (char *)"bash";
    argv[3] = current_word_index;
    argv[4] = (char *)"0";
    argv[5] = line;
    argv[6] = (char *)"=:";

    /*
     * Append the original command-line words and construct COMP_LINE.
     */
    for(i = 0; i < words_count; i++)
    {
        if(!words[i])
            goto cleanup;

        argv[7 + i] = (char *)words[i];

        if(i > 0)
        {
            if(line_length + 1 >= sizeof(line))
                goto cleanup;

            line[line_length++] = ' ';
        }

        word_length = strlen(words[i]);

        if(word_length > sizeof(line) - line_length - 1)
            goto cleanup;

        memcpy(line + line_length, words[i], word_length);

        line_length += word_length;
        line[line_length] = '\0';
    }

    argc = (int)(7 + words_count);

    /*
     * Parse the builtin completion request.
     */
    rc = aparse_parse_from_argv(
            argc,
            argv,
            args,
            args_count,
            &aparse_default_config,
            &completion_result);

    if(rc != APARSE_ERR_USER ||
       completion_result.user_error != APARSE_UERR_BUILTIN_ACTION ||
       completion_result.builtin_action != APARSE_BUILTIN_ACTION_COMPLETION)
    {
        goto cleanup;
    }

    /*
     * Print using the public API.
     */
    success = test_completion_print_result(
            file,
            args,
            args_count,
            &completion_result);

cleanup:
    aparse_destroy_result(
            &completion_result,
            &aparse_default_config);

    return success;
}


static bool test_completion_print_powershell(
        FILE *file,
        const aparse_argument_t *args,
        size_t args_count,
        const char *const *words,
        size_t words_count)
{
    char *argv[3 + TEST_COMPLETION_MAX_WORDS] = {0};
    int argc = 0;
    size_t i = 0;
    aparse_result_t completion_result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    bool success = false;

    if(!file || !words || words_count == 0 ||
       words_count > TEST_COMPLETION_MAX_WORDS)
    {
        return false;
    }

    argv[0] = (char *)"test-app";
    argv[1] = (char *)"__complete";
    argv[2] = (char *)"powershell";

    for(i = 0; i < words_count; i++)
    {
        if(!words[i])
            goto cleanup;

        argv[3 + i] = (char *)words[i];
    }

    argc = (int)(3 + words_count);
    rc = aparse_parse_from_argv(
            argc,
            argv,
            args,
            args_count,
            &aparse_default_config,
            &completion_result);

    if(rc != APARSE_ERR_USER ||
       completion_result.user_error != APARSE_UERR_BUILTIN_ACTION ||
       completion_result.builtin_action != APARSE_BUILTIN_ACTION_COMPLETION ||
       completion_result.completion.shell != APARSE_COMPLETION_POWERSHELL ||
       completion_result.completion.current_word != words_count - 1)
    {
        goto cleanup;
    }

    success = test_completion_print_result(
            file,
            args,
            args_count,
            &completion_result);

cleanup:
    aparse_destroy_result(&completion_result, &aparse_default_config);
    return success;
}


static bool test_completion_file_text_contains(FILE *file, const char *expected)
{
    char content[8192] = {0};
    size_t length = 0;

    if(!file || !expected)
        return false;

    if(fflush(file) != 0)
        return false;

    rewind(file);
    length = fread(content, 1, sizeof(content) - 1, file);
    content[length] = '\0';

    return strstr(content, expected) != NULL;
}


/*
 * Completion script argument tests.
 */

TEST test_completion_script_separate_value(void)
{
    char *argv[] = {
        (char *)"test-app",
        (char *)"--completion-script",
        (char *)"bash"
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
    ASSERT_EQ(APARSE_UERR_BUILTIN_ACTION, result.user_error);
    ASSERT_EQ(APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT, result.builtin_action);
    ASSERT_EQ(APARSE_COMPLETION_BASH, result.completion.shell);
    ASSERT_STR_EQ("test-app", result.program);

    aparse_destroy_result(&result, &aparse_default_config);

    PASS();
}


TEST test_completion_script_inline_value(void)
{
    char *argv[] = {
        (char *)"test-app",
        (char *)"--completion-script=bash"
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
    ASSERT_EQ(APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT, result.builtin_action);
    ASSERT_EQ(APARSE_COMPLETION_BASH, result.completion.shell);

    aparse_destroy_result(&result, &aparse_default_config);

    PASS();
}


TEST test_completion_script_missing_value_uses_builtin_marker(void)
{
    char *argv[] = {
        (char *)"test-app",
        (char *)"--completion-script"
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
    ASSERT_EQ(APARSE_UERR_MISSING_VALUE, result.user_error);
    ASSERT_EQ(
            (uintptr_t)APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT,
            (uintptr_t)result.arg);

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
    ASSERT_EQ(
            (uintptr_t)APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT,
            (uintptr_t)result.arg);
    ASSERT_STR_EQ("fish", result.value);
    ASSERT_EQ(APARSE_COMPLETION_NONE, result.completion.shell);

    aparse_destroy_result(&result, &aparse_default_config);

    PASS();
}


/*
 * Argument and extension completion tests.
 */

TEST test_completion_uses_argument_definitions_and_extensions(void)
{
    char *mode = NULL;
    bool root_flag = false;
    bool child_flag = false;

    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--mode",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED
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

    static const char *const words[] = {
        "test-app", "build", ""
    };
    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    /* Completion context comes from the builtin request, not a normal parse. */
    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            2));

    ASSERT(test_completion_file_contains(file, "--mode"));
    ASSERT(test_completion_file_contains(file, "--child-only"));
    ASSERT(test_completion_file_contains(file, "--root-only"));
    ASSERT(!test_completion_file_contains(file, "build"));

    fclose(file);

    PASS();
}

TEST test_completion_callback_from_extension(void)
{
    static const char *const mode_values[] = {"json", "yaml"};
    static test_completion_set_t mode_completion = {
        mode_values, sizeof(mode_values) / sizeof(mode_values[0])
    };

    static const char *const words[] = {
        "test-app", "--mode", "y"
    };

    char *mode = NULL;

    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--mode",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &mode_completion,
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

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            2));

    ASSERT(test_completion_file_contains(file, "yaml"));
    ASSERT(!test_completion_file_contains(file, "json"));

    fclose(file);

    PASS();
}


TEST test_completion_supports_nested_extensions(void)
{
    static const char *const values[] = {"json", "yaml"};
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };

    static const char *const value_words[] = {
        "test-app", "--nested-mode", "y"
    };

    static const char *const option_words[] = {
        "test-app", "--nested"
    };

    static const char *const attached_words[] = {
        "test-app", "--nested-mode=y"
    };

    char *mode = NULL;

    const aparse_argument_t nested_args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--nested-mode",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &completion,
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

    FILE *file = NULL;

    /*
     * Nested extension value completion.
     */
    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            value_words,
            sizeof(value_words) / sizeof(value_words[0]),
            2));

    ASSERT(test_completion_file_contains(file, "yaml"));
    ASSERT(!test_completion_file_contains(file, "json"));

    fclose(file);

    /*
     * Nested extension option spelling completion.
     */
    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            option_words,
            sizeof(option_words) / sizeof(option_words[0]),
            1));

    ASSERT(test_completion_file_contains(file, "--nested-mode"));

    fclose(file);

    /*
     * Nested extension attached-value completion.
     */
    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            attached_words,
            sizeof(attached_words) / sizeof(attached_words[0]),
            1));

    ASSERT(test_completion_file_contains(file, "--nested-mode=yaml"));
    ASSERT(!test_completion_file_contains(file, "--nested-mode=json"));

    fclose(file);

    PASS();
}


TEST test_completion_positional_callback_from_extension(void)
{
    static const char *const values[] = {"debug", "release"};
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };

    static const char *const words[] = {
        "test-app", "rel"
    };

    char *mode = NULL;

    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_STRING,
            .metavar = "MODE",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &completion,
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

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            1));

    ASSERT(test_completion_file_contains(file, "release"));
    ASSERT(!test_completion_file_contains(file, "debug"));

    fclose(file);

    PASS();
}


/*
 * Subcommand completion tests.
 */

TEST test_completion_drops_child_frame_after_parent_resumes(void)
{
    static const char *const words[] = {
        "test-app", "build", "a", "--release", ""
    };

    char *source = NULL;
    bool root_release = false;
    bool child_only = false;

    const aparse_argument_t build_args[] = {
        APARSE_EZ_POSITIONAL_STRING("SOURCE", &source, "Source directory"),
        APARSE_EZ_FLAG(NULL, "--child-only", &child_only,
                "Child-only option")
    };

    const aparse_argument_t commands[] = {
        APARSE_EZ_SUBPARSER("build", "Build the project", build_args)
    };

    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG(NULL, "--release", &root_release,
                "Enable release mode"),
        APARSE_EZ_SUBPARSERS("COMMAND", commands)
    };

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            4));

    ASSERT(test_completion_file_contains(file, "--release"));
    ASSERT(!test_completion_file_contains(file, "--child-only"));

    fclose(file);

    PASS();
}


TEST test_completion_completes_current_positional_in_deepest_frame(void)
{
    static const char *const values[] = {
        "alpha", "amber", "beta"
    };
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };
    static const char *const words[] = {
        "test-app", "build", "a"
    };

    char *source = NULL;
    bool root_release = false;
    bool child_only = false;

    const aparse_argument_t build_args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_STRING,
            .metavar = "SOURCE",
            .out_val = &source,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &completion,
            .completion_fn = test_completion_emit_set
        },
        APARSE_EZ_FLAG(NULL, "--child-only", &child_only,
                "Child-only option")
    };

    const aparse_argument_t commands[] = {
        APARSE_EZ_SUBPARSER("build", "Build the project", build_args)
    };

    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG(NULL, "--release", &root_release,
                "Enable release mode"),
        APARSE_EZ_SUBPARSERS("COMMAND", commands)
    };

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            2));

    ASSERT(test_completion_file_contains(file, "alpha"));
    ASSERT(test_completion_file_contains(file, "amber"));
    ASSERT(!test_completion_file_contains(file, "beta"));

    fclose(file);

    PASS();
}


TEST test_completion_uses_deepest_frame_before_parent_for_current_word(void)
{
    static const char *const words[] = {
        "test-app", "build", "a", ""
    };

    char *source = NULL;
    bool root_release = false;
    bool child_only = false;

    const aparse_argument_t build_args[] = {
        APARSE_EZ_POSITIONAL_STRING("SOURCE", &source, "Source directory"),
        APARSE_EZ_FLAG(NULL, "--child-only", &child_only,
                "Child-only option")
    };

    const aparse_argument_t commands[] = {
        APARSE_EZ_SUBPARSER("build", "Build the project", build_args)
    };

    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG(NULL, "--release", &root_release,
                "Enable release mode"),
        APARSE_EZ_SUBPARSERS("COMMAND", commands)
    };

    FILE *file = NULL;
    size_t child_index = 0;
    size_t parent_index = 0;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            3));

    child_index = test_completion_file_index(file, "--child-only");
    parent_index = test_completion_file_index(file, "--release");

    ASSERT(child_index != SIZE_MAX);
    ASSERT(parent_index != SIZE_MAX);
    ASSERT(child_index < parent_index);

    fclose(file);

    PASS();
}


TEST test_completion_keeps_child_frame_when_input_ends_in_child(void)
{
    static const char *const words[] = {
        "test-app", "build", ""
    };

    char *source = NULL;
    bool root_release = false;
    bool child_only = false;

    const aparse_argument_t build_args[] = {
        APARSE_EZ_POSITIONAL_STRING("SOURCE", &source, "Source directory"),
        APARSE_EZ_FLAG(NULL, "--child-only", &child_only,
                "Child-only option")
    };

    const aparse_argument_t commands[] = {
        APARSE_EZ_SUBPARSER("build", "Build the project", build_args)
    };

    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG(NULL, "--release", &root_release,
                "Enable release mode"),
        APARSE_EZ_SUBPARSERS("COMMAND", commands)
    };

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            2));

    ASSERT(test_completion_file_contains(file, "--release"));
    ASSERT(test_completion_file_contains(file, "--child-only"));

    fclose(file);

    PASS();
}


TEST test_completion_subcommands_are_discovered_from_scope(void)
{
    static const char *const words[] = {
        "test-app", "b"
    };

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

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            1));

    ASSERT(test_completion_file_contains(file, "build"));
    ASSERT(!test_completion_file_contains(file, "clean"));

    fclose(file);

    PASS();
}


TEST test_completion_recommends_subcommands_for_builtin_request(void)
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

    const aparse_argument_t nested_extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_SUBPARSERS,
            .children = commands,
            .children_count = sizeof(commands) / sizeof(commands[0])
        }
    };

    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = nested_extension_args,
            .children_count = sizeof(nested_extension_args) /
                    sizeof(nested_extension_args[0])
        }
    };

    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = extension_args,
            .children_count = sizeof(extension_args) / sizeof(extension_args[0])
        }
    };

    char *argv[] = {
        (char *)"test-app",
        (char *)"__complete",
        (char *)"bash",
        (char *)"1",
        (char *)"0",
        (char *)"test-app bu",
        (char *)"=:",
        (char *)"test-app",
        (char *)"bu"
    };

    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    const char *prefix = NULL;
    FILE *file = NULL;

    rc = aparse_parse_from_argv(
            (int)(sizeof(argv) / sizeof(argv[0])),
            argv,
            args,
            sizeof(args) / sizeof(args[0]),
            &aparse_default_config,
            &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_BUILTIN_ACTION, result.user_error);
    ASSERT_EQ(APARSE_BUILTIN_ACTION_COMPLETION, result.builtin_action);
    ASSERT_EQ(1, result.stack_frame_count);
    ASSERT_EQ(1, result.completion.current_word);

    prefix = aparse_array_get(
            &result.completion.words,
            const char *,
            result.completion.current_word);

    ASSERT(prefix != NULL);
    ASSERT_STR_EQ("bu", prefix);

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print_result(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            &result));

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

    static const char *const words[] = {
        "test-app", "--mode=y"
    };

    char *mode = NULL;

    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--mode",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &mode_completion,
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

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            1));

    ASSERT(test_completion_file_contains(file, "--mode=yaml"));
    ASSERT(!test_completion_file_contains(file, "--mode=json"));

    fclose(file);

    PASS();
}


TEST test_powershell_completion_top_level_options(void)
{
    static const char *const words[] = {
        "test-app", "--ver"
    };

    bool verbose = false;
    bool versioned = false;
    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG(NULL, "--verbose", &verbose, "Verbose output"),
        APARSE_EZ_FLAG(NULL, "--versioned", &versioned, "Versioned output")
    };
    FILE *file = tmpfile();

    ASSERT(file != NULL);
    ASSERT(test_completion_print_powershell(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0])));
    ASSERT(test_completion_file_contains(file, "--verbose"));
    ASSERT(test_completion_file_contains(file, "--versioned"));

    fclose(file);
    PASS();
}


TEST test_powershell_completion_in_deepest_subcommand(void)
{
    static const char *const values[] = {
        "alpha", "amber", "beta"
    };
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };
    static const char *const words[] = {
        "test-app", "build", "a"
    };

    char *source = NULL;
    const aparse_argument_t build_args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_STRING,
            .metavar = "SOURCE",
            .out_val = &source,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &completion,
            .completion_fn = test_completion_emit_set
        }
    };
    const aparse_argument_t commands[] = {
        APARSE_EZ_SUBPARSER("build", "Build the project", build_args)
    };
    const aparse_argument_t args[] = {
        APARSE_EZ_SUBPARSERS("COMMAND", commands)
    };
    FILE *file = tmpfile();

    ASSERT(file != NULL);
    ASSERT(test_completion_print_powershell(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0])));
    ASSERT(test_completion_file_contains(file, "alpha"));
    ASSERT(test_completion_file_contains(file, "amber"));
    ASSERT(!test_completion_file_contains(file, "beta"));

    fclose(file);
    PASS();
}


TEST test_powershell_completion_attached_option_value(void)
{
    static const char *const values[] = {"json", "yaml"};
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };
    static const char *const words[] = {
        "test-app", "--format=y"
    };

    char *format = NULL;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--format",
            .out_val = &format,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &completion,
            .completion_fn = test_completion_emit_set
        }
    };
    FILE *file = tmpfile();

    ASSERT(file != NULL);
    ASSERT(test_completion_print_powershell(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0])));
    ASSERT(test_completion_file_contains(file, "--format=yaml"));
    ASSERT(!test_completion_file_contains(file, "--format=json"));

    fclose(file);
    PASS();
}


TEST test_powershell_completion_keeps_trailing_empty_word(void)
{
    static const char *const values[] = {"alpha", "beta"};
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };
    static const char *const words[] = {
        "test-app", "build", ""
    };

    char *source = NULL;
    bool child_flag = false;
    const aparse_argument_t build_args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_STRING,
            .metavar = "SOURCE",
            .out_val = &source,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &completion,
            .completion_fn = test_completion_emit_set
        },
        APARSE_EZ_FLAG(NULL, "--child-only", &child_flag, "Child option")
    };
    const aparse_argument_t commands[] = {
        APARSE_EZ_SUBPARSER("build", "Build the project", build_args)
    };
    const aparse_argument_t args[] = {
        APARSE_EZ_SUBPARSERS("COMMAND", commands)
    };
    FILE *file = tmpfile();

    ASSERT(file != NULL);
    ASSERT(test_completion_print_powershell(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0])));
    ASSERT(test_completion_file_contains(file, "alpha"));
    ASSERT(test_completion_file_contains(file, "beta"));
    ASSERT(test_completion_file_contains(file, "--child-only"));

    fclose(file);
    PASS();
}


TEST test_powershell_completion_script_quotes_command_and_tracks_cursor(void)
{
    char *argv[] = {
        (char *)"C:\\Tools\\A'B\\test-app.exe",
        (char *)"--completion-script",
        (char *)"powershell"
    };
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;
    FILE *file = tmpfile();

    ASSERT(file != NULL);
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
    ASSERT_EQ(APARSE_COMPLETION_POWERSHELL, result.completion.shell);
    ASSERT(test_completion_print_script(file, &result));

    ASSERT(test_completion_file_text_contains(
            file,
            "$aparseCommand = 'C:\\Tools\\A''B\\test-app.exe'"));
    ASSERT(test_completion_file_text_contains(
            file,
            "$aparseCommandNames = @('C:\\Tools\\A''B\\test-app.exe', 'test-app.exe', 'test-app')"));
    ASSERT(test_completion_file_text_contains(file, "$aparseCommandNames += $aparseExecutablePath"));
    ASSERT(test_completion_file_text_contains(file, "$commandAst.GetCommandName()"));
    ASSERT(test_completion_file_text_contains(
            file,
            "WildcardPattern]::Escape($aparseCommand)"));
    ASSERT(test_completion_file_text_contains(file, "[System.Management.Automation.WildcardPattern]::Escape($aparseInvokedCommand)"));
    ASSERT(test_completion_file_text_contains(file, "$aparseScriptBlock = $aparseScriptBlock.GetNewClosure()"));
    ASSERT(test_completion_file_text_contains(file, "Register-ArgumentCompleter -NativeFallback -ScriptBlock $aparseScriptBlock"));
    ASSERT(test_completion_file_text_contains(file, "Parameters.ContainsKey('NativeFallback')"));
    ASSERT(test_completion_file_text_contains(file, "$env:APARSE_DISABLE_NATIVE_FALLBACK -ne '1'"));
    ASSERT(test_completion_file_text_contains(file, "$extent.EndOffset -lt $cursorPosition"));
    ASSERT(test_completion_file_text_contains(file, "& $aparseExecutablePath __complete powershell @aparseWords"));
    ASSERT(test_completion_file_text_contains(
            file,
            "$candidate.Replace(\"'\", \"''\")"));
    ASSERT(test_completion_file_text_contains(
            file,
            "[A-Za-z0-9_./\\x5C:=+-]+"));
    ASSERT(test_completion_file_text_contains(
            file,
            "[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)"));

    fclose(file);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_completion_script_action_suggests_bash(void)
{
    static const char *const words[] = {
        "test-app", "--completion-script", "b"
    };

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            NULL,
            0,
            words,
            sizeof(words) / sizeof(words[0]),
            2));

    ASSERT(test_completion_file_contains(file, "bash"));

    fclose(file);

    PASS();
}


TEST test_completion_script_action_suggests_powershell(void)
{
    static const char *const words[] = {
        "test-app", "--completion-script", "p"
    };
    FILE *file = tmpfile();

    ASSERT(file != NULL);
    ASSERT(test_completion_print(
            file,
            NULL,
            0,
            words,
            sizeof(words) / sizeof(words[0]),
            2));
    ASSERT(test_completion_file_contains(file, "powershell"));

    fclose(file);
    PASS();
}

TEST test_completion_attached_value_for_option_without_dash_prefix(void)
{
    static const char *const mode_values[] = {"json", "yaml"};
    static test_completion_set_t mode_completion = {
        mode_values, sizeof(mode_values) / sizeof(mode_values[0])
    };

    static const char *const words[] = {
        "test-app", "mode=y"
    };

    char *mode = NULL;

    const aparse_argument_t nested_args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "mode",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &mode_completion,
            .completion_fn = test_completion_emit_set
        }
    };

    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = nested_args,
            .children_count = sizeof(nested_args) / sizeof(nested_args[0])
        }
    };

    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = extension_args,
            .children_count = sizeof(extension_args) / sizeof(extension_args[0])
        }
    };

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            1));

    ASSERT(test_completion_file_contains(file, "mode=yaml"));
    ASSERT(!test_completion_file_contains(file, "mode=json"));

    fclose(file);

    PASS();
}


TEST test_completion_positional_callback_and_options_for_dash_prefix(void)
{
    static const char *const values[] = {"--debug", "--release"};
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };

    static const char *const words[] = {
        "test-app", "--d"
    };

    char *mode = NULL;
    bool verbose = false;

    const aparse_argument_t positional_args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_STRING,
            .metavar = "MODE",
            .out_val = &mode,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &completion,
            .completion_fn = test_completion_emit_set
        }
    };

    const aparse_argument_t extension_args[] = {
        {
            .kind = APARSE_ARGUMENT_EXTENSION,
            .children = positional_args,
            .children_count = sizeof(positional_args) / sizeof(positional_args[0])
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
            .longopt = "--debug-option",
            .out_val = &verbose,
            .size = sizeof(verbose)
        }
    };

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            1));

    ASSERT(test_completion_file_contains(file, "--debug"));
    ASSERT(test_completion_file_contains(file, "--debug-option"));

    fclose(file);

    PASS();
}


TEST test_completion_pending_value_still_suggests_options(void)
{
    static const char *const values[] = {"--json", "--yaml"};
    static test_completion_set_t completion = {
        values, sizeof(values) / sizeof(values[0])
    };

    static const char *const words[] = {
        "test-app", "--format", "--v"
    };

    char *format = NULL;
    bool verbose = false;

    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_STRING,
            .longopt = "--format",
            .out_val = &format,
            .size = APARSE_STRING_UNBOUNDED,
            .userdata = &completion,
            .completion_fn = test_completion_emit_set
        },
        {
            .kind = APARSE_ARGUMENT_FLAG,
            .type = APARSE_TYPE_BOOL,
            .action = APARSE_ACTION_STORE_TRUE,
            .longopt = "--verbose",
            .out_val = &verbose,
            .size = sizeof(verbose)
        }
    };

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            2));

    ASSERT(test_completion_file_contains(file, "--verbose"));
    ASSERT(!test_completion_file_contains(file, "--json"));

    fclose(file);

    PASS();
}


TEST test_completion_subcommands_do_not_depend_on_prefix_spelling(void)
{
    static const char *const words[] = {
        "test-app", "-b"
    };

    const aparse_argument_t commands[] = {
        {
            .kind = APARSE_ARGUMENT_SUBPARSER,
            .longopt = "-build"
        }
    };

    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_SUBPARSERS,
            .children = commands,
            .children_count = sizeof(commands) / sizeof(commands[0])
        }
    };

    FILE *file = NULL;

    file = tmpfile();
    ASSERT(file != NULL);

    ASSERT(test_completion_print(
            file,
            args,
            sizeof(args) / sizeof(args[0]),
            words,
            sizeof(words) / sizeof(words[0]),
            1));

    ASSERT(test_completion_file_contains(file, "-build"));

    fclose(file);

    PASS();
}


/*
 * Completion test suite.
 */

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
    RUN_TEST(test_completion_drops_child_frame_after_parent_resumes);
    RUN_TEST(test_completion_completes_current_positional_in_deepest_frame);
    RUN_TEST(test_completion_uses_deepest_frame_before_parent_for_current_word);
    RUN_TEST(test_completion_keeps_child_frame_when_input_ends_in_child);
    RUN_TEST(test_completion_subcommands_are_discovered_from_scope);
    RUN_TEST(test_completion_recommends_subcommands_for_builtin_request);
    RUN_TEST(test_completion_attached_callback_from_extension);
    RUN_TEST(test_powershell_completion_top_level_options);
    RUN_TEST(test_powershell_completion_in_deepest_subcommand);
    RUN_TEST(test_powershell_completion_attached_option_value);
    RUN_TEST(test_powershell_completion_keeps_trailing_empty_word);
    RUN_TEST(test_powershell_completion_script_quotes_command_and_tracks_cursor);
    RUN_TEST(test_completion_script_action_suggests_bash);
    RUN_TEST(test_completion_script_action_suggests_powershell);
    RUN_TEST(test_completion_attached_value_for_option_without_dash_prefix);
    RUN_TEST(test_completion_positional_callback_and_options_for_dash_prefix);
    RUN_TEST(test_completion_pending_value_still_suggests_options);
    RUN_TEST(test_completion_subcommands_do_not_depend_on_prefix_spelling);
}