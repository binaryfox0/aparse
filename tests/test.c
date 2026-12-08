#include "greatest.h"

GREATEST_MAIN_DEFS();

SUITE_EXTERN(test_ez_suite);
SUITE_EXTERN(test_float_suite);
SUITE_EXTERN(test_integer_suite);
SUITE_EXTERN(test_multi_suite);
SUITE_EXTERN(test_win32cmdline_suite);

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_SUITE(test_ez_suite);
    RUN_SUITE(test_float_suite);
    RUN_SUITE(test_integer_suite);
    RUN_SUITE(test_multi_suite);
    RUN_SUITE(test_win32cmdline_suite);
    GREATEST_MAIN_END();
}