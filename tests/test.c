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

#include "greatest.h"

GREATEST_MAIN_DEFS();

SUITE_EXTERN(test_ez_suite);
SUITE_EXTERN(test_float_suite);
SUITE_EXTERN(test_integer_suite);
SUITE_EXTERN(test_multi_suite);
SUITE_EXTERN(test_win32cmdline_suite);
SUITE_EXTERN(test_completion_suite);

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_SUITE(test_ez_suite);
    RUN_SUITE(test_float_suite);
    RUN_SUITE(test_integer_suite);
    RUN_SUITE(test_multi_suite);
    RUN_SUITE(test_win32cmdline_suite);
    RUN_SUITE(test_completion_suite);
    GREATEST_MAIN_END();
}