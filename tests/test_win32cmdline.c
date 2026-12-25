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

#include <stdbool.h>
#include <string.h>

#include <aparse/aparse.h>
#include "aparse_internal.h"
#include "greatest.h"

#define ARRAY_COUNT(array_) (sizeof(array_) / sizeof((array_)[0]))

static bool win32_tokens_match(
        const char *cmdline,
        const char *const *expected,
        const size_t expected_count)
{
    char *argv[16] = {0};
    char storage[256] = {0};
    char sentinel[] = "unchanged";
    size_t argument_count = 0;
    size_t character_count = 0;
    size_t parsed_argument_count = 0;
    size_t parsed_character_count = 0;
    size_t expected_characters = 0;

    if(expected_count >= ARRAY_COUNT(argv))
        return false;

    aparse__parse_win32_cmdline(
            cmdline, NULL, NULL, &argument_count, &character_count);
    if(argument_count != expected_count || character_count > sizeof(storage))
        return false;

    argv[expected_count] = sentinel;
    aparse__parse_win32_cmdline(
            cmdline, argv, storage,
            &parsed_argument_count, &parsed_character_count);
    if(parsed_argument_count != expected_count ||
       parsed_character_count != character_count ||
       argv[expected_count] != sentinel)
        return false;

    for(size_t i = 0; i < expected_count; i++)
    {
        if(!argv[i] || strcmp(argv[i], expected[i]) != 0)
            return false;
        expected_characters += strlen(expected[i]) + 1;
    }

    return expected_characters == character_count;
}

TEST test_win32_cmdline_parsing(void)
{
    char *word = NULL;
    int number = 0;
    const char cmdline[] = {
        'a', 'p', 'p', ' ', '"', 't', 'w', 'o', ' ', 'w', 'o', 'r', 'd', 's',
        '"', ' ', '4', '2'
    };
    const aparse_argument_t args[] = {
        APARSE_EZ_POSITIONAL_STRING("WORD", &word, "word"),
        APARSE_EZ_POSITIONAL_INT("NUMBER", &number, "number")
    };
    aparse_result_t result = {0};
    const aparse_error_t status = aparse_parse_from_win32_cmdline(
            cmdline, sizeof(cmdline), args, ARRAY_COUNT(args),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, status);
    ASSERT_EQ(APARSE_UERR_OK, result.user_error);
    ASSERT_STR_EQ("two words", word);
    ASSERT_EQ(42, number);
    ASSERT(result.cmdline.tok != NULL);
    ASSERT(result.cmdline.utf16_toks != NULL);
    ASSERT_EQ(3, result.cmdline.tok_count);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_win32_tokenizer_whitespace_and_quotes(void)
{
    const char *const expected[] = {
        "app", "one", "two", "three four", "", "end"
    };

    ASSERT(win32_tokens_match(
                "app\tone  two\t\"three four\" \"\" end",
                expected, ARRAY_COUNT(expected)));
    PASS();
}

TEST test_win32_tokenizer_backslashes_and_crt_quotes(void)
{
    const char *const expected[] = {
        "app", "a\\b c", "d\"e", "a \"b\" c"
    };

    ASSERT(win32_tokens_match(
                "app a\\\\\"b c\" d\\\"e \"a \"\"b\"\" c\"",
                expected, ARRAY_COUNT(expected)));
    PASS();
}

TEST test_win32_tokenizer_program_name_and_unclosed_quote(void)
{
    const char *const quoted_program[] = {
        "C:\\Program Files\\app.exe", "arg"
    };
    const char *const backslash_before_program_quote[] = {"app\\", "arg"};
    const char *const unclosed_quote[] = {
        "app", "unfinished phrase"
    };
    const char *const leading_space[] = {"", "app"};
    const char *const empty_command_line[] = {""};

    ASSERT(win32_tokens_match(
                "\"C:\\Program Files\\app.exe\" arg",
                quoted_program, ARRAY_COUNT(quoted_program)));
    ASSERT(win32_tokens_match(
                "\"app\\\" arg",
                backslash_before_program_quote,
                ARRAY_COUNT(backslash_before_program_quote)));
    ASSERT(win32_tokens_match(
                "app \"unfinished phrase",
                unclosed_quote, ARRAY_COUNT(unclosed_quote)));
    ASSERT(win32_tokens_match(" app", leading_space,
                ARRAY_COUNT(leading_space)));
    ASSERT(win32_tokens_match("", empty_command_line,
                ARRAY_COUNT(empty_command_line)));
    PASS();
}

SUITE(test_win32cmdline_suite)
{
    RUN_TEST(test_win32_cmdline_parsing);
    RUN_TEST(test_win32_tokenizer_whitespace_and_quotes);
    RUN_TEST(test_win32_tokenizer_backslashes_and_crt_quotes);
    RUN_TEST(test_win32_tokenizer_program_name_and_unclosed_quote);
}