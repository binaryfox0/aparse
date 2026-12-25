#include <string.h>

#include <greatest.h>
#include <aparse/aparse.h>

#define ARRAY_COUNT(x) (sizeof(x) / sizeof((x)[0]))

TEST test_cmdline_has_utf8_and_utf16_tokens(void)
{
    char arg0[] = "app";
    char arg1[] = "hello";
    char arg2[] = "世界";
    char *argv[] = {arg0, arg1, arg2};
    aparse_config_t config = aparse_default_config;
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    config.start_idx = 3;
    rc = aparse_parse_from_argv(3, argv, NULL, 0, &config, &result);

    ASSERT_EQ(APARSE_ERR_OK, rc);
    ASSERT_EQ(3, result.cmdline.tok_count);
    ASSERT_STR_EQ("app", result.cmdline.tok[0]);
    ASSERT_STR_EQ("hello", result.cmdline.tok[1]);
    ASSERT_STR_EQ("世界", result.cmdline.tok[2]);
    ASSERT_EQ(0, result.cmdline.utf16_toks[0][3]);
    ASSERT_EQ('h', result.cmdline.utf16_toks[1][0]);
    ASSERT_EQ(0x4e16, result.cmdline.utf16_toks[2][0]);
    ASSERT_EQ(0x754c, result.cmdline.utf16_toks[2][1]);
    ASSERT_EQ(0, result.cmdline.utf16_toks[2][2]);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_utf16_string_borrowed_value(void)
{
    char arg0[] = "app";
    char arg1[] = "héllo 😀";
    char *argv[] = {arg0, arg1};
    const uint16_t *value = NULL;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_UTF16_STRING,
            .action = APARSE_ACTION_STORE,
            .size = APARSE_STRING_UNBOUNDED,
            .out_val = &value
        }
    };
    const uint16_t expected[] = {
        'h', 0x00e9, 'l', 'l', 'o', ' ', 0xd83d, 0xde00, 0
    };
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    rc = aparse_parse_from_argv(2, argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, rc);
    ASSERT(value == result.cmdline.utf16_toks[1]);
    ASSERT(memcmp(value, expected, sizeof(expected)) == 0);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_utf16_string_bounded_value(void)
{
    char arg0[] = "app";
    char arg1[] = "café";
    char *argv[] = {arg0, arg1};
    uint16_t value[8] = {0};
    const uint16_t expected[] = {'c', 'a', 'f', 0x00e9, 0};
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_UTF16_STRING,
            .action = APARSE_ACTION_STORE,
            .size = ARRAY_COUNT(value),
            .out_val = value
        }
    };
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    rc = aparse_parse_from_argv(2, argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, rc);
    ASSERT(memcmp(value, expected, sizeof(expected)) == 0);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_utf16_inline_option_value(void)
{
    char arg0[] = "app";
    char arg1[] = "--name=世界";
    char *argv[] = {arg0, arg1};
    const uint16_t *value = NULL;
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_UTF16_STRING,
            .action = APARSE_ACTION_STORE,
            .shortopt = "-n",
            .longopt = "--name",
            .size = APARSE_STRING_UNBOUNDED,
            .out_val = &value
        }
    };
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    rc = aparse_parse_from_argv(2, argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_OK, rc);
    ASSERT(value == result.cmdline.utf16_toks[1] + 7);
    ASSERT_EQ(0x4e16, value[0]);
    ASSERT_EQ(0x754c, value[1]);
    ASSERT_EQ(0, value[2]);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_utf16_string_array_values(void)
{
    char arg0[] = "app";
    char arg1[] = "--name";
    char arg2[] = "alpha";
    char arg3[] = "βeta";
    char *argv[] = {arg0, arg1, arg2, arg3};
    aparse_array_t values = {0};
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_OPTION,
            .type = APARSE_TYPE_UTF16_STRING,
            .action = APARSE_ACTION_APPEND,
            .longopt = "--name",
            .size = APARSE_STRING_UNBOUNDED,
            .nargs = APARSE_NARGS(APARSE_NARGS_EXACT, 2),
            .out_val = &values
        }
    };
    aparse_result_t result = {0};
    const aparse_error_t rc = aparse_parse_from_argv(
            4, argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);
    const uint16_t *const *items = values.data;

    ASSERT_EQ(APARSE_ERR_OK, rc);
    ASSERT_EQ(2, values.size);
    ASSERT(items[0] == result.cmdline.utf16_toks[2]);
    ASSERT(items[1] == result.cmdline.utf16_toks[3]);
    ASSERT_EQ('a', items[0][0]);
    ASSERT_EQ(0x03b2, items[1][0]);

    aparse_destroy_array(&values, &aparse_default_config);
    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_utf16_bounded_value_overflow(void)
{
    char arg0[] = "app";
    char arg1[] = "long value";
    char *argv[] = {arg0, arg1};
    uint16_t value[4] = {0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa};
    const aparse_argument_t args[] = {
        {
            .kind = APARSE_ARGUMENT_POSITIONAL,
            .type = APARSE_TYPE_UTF16_STRING,
            .action = APARSE_ACTION_STORE,
            .size = ARRAY_COUNT(value),
            .out_val = value
        }
    };
    aparse_result_t result = {0};
    aparse_error_t rc = APARSE_ERR_OK;

    rc = aparse_parse_from_argv(2, argv, args, ARRAY_COUNT(args),
            &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_USER, rc);
    ASSERT_EQ(APARSE_UERR_VALUE_OVERFLOW, result.user_error);
    ASSERT_EQ(2, result.cmdline.tok_count);
    ASSERT_EQ(0xaaaa, value[0]);
    ASSERT_EQ(0xaaaa, value[1]);
    ASSERT_EQ(0xaaaa, value[2]);
    ASSERT_EQ(0xaaaa, value[3]);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

TEST test_cmdline_rejects_invalid_utf8(void)
{
    char arg0[] = "app";
    char arg1[] = {(char)0xff, '\0'};
    char *argv[] = {arg0, arg1};
    aparse_result_t result = {0};
    const aparse_error_t rc = aparse_parse_from_argv(
            2, argv, NULL, 0, &aparse_default_config, &result);

    ASSERT_EQ(APARSE_ERR_INVALID_ENCODING, rc);
    ASSERT(result.cmdline.tok == NULL);
    ASSERT(result.cmdline.utf16_toks == NULL);
    ASSERT_EQ(0, result.cmdline.tok_count);

    aparse_destroy_result(&result, &aparse_default_config);
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(test_cmdline_has_utf8_and_utf16_tokens);
    RUN_TEST(test_utf16_string_borrowed_value);
    RUN_TEST(test_utf16_string_bounded_value);
    RUN_TEST(test_utf16_inline_option_value);
    RUN_TEST(test_utf16_string_array_values);
    RUN_TEST(test_utf16_bounded_value_overflow);
    RUN_TEST(test_cmdline_rejects_invalid_utf8);
    GREATEST_MAIN_END();
}
