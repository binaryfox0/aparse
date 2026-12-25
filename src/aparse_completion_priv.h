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

#ifndef APARSE_COMPLETION_PRIV_H
#define APARSE_COMPLETION_PRIV_H

#include <aparse/aparse.h>

void aparse__print_completion_candidates(
        const aparse_argument_t *args,
        size_t args_count,
        const aparse_result_t *result,
        const aparse_config_t *config);
void aparse__print_bash_completion(
        const aparse_argument_t *args,
        size_t args_count,
        const aparse_result_t *result,
        const aparse_config_t *config);
void aparse__print_powershell_completion(
        const aparse_argument_t *args,
        size_t args_count,
        const aparse_result_t *result,
        const aparse_config_t *config);
void aparse__print_bash_completion_script(const aparse_result_t *result);
void aparse__print_powershell_completion_script(const aparse_result_t *result);

void aparse__destroy_completion(
        aparse_completion_t *completion,
        const aparse_config_t *config);


#endif /* APARSE_COMPLETION_PRIV_H */