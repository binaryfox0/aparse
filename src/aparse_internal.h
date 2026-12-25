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

#ifndef APARSE_INTERNAL_H
#define APARSE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <aparse/aparse.h>

/* ========================================================================= */
/* MARK: Constants and helper macros                                         */
/* ========================================================================= */

#define APARSE__CONST_CAST(type, x) ((type)(uintptr_t)(x))
#define APARSE__MAX(a, b) ((a) > (b) ? (a) : (b))
#define APARSE__MIN(a, b) ((a) < (b) ? (a) : (b))

/* ========================================================================= */
/* MARK: Internal types                                                      */
/* ========================================================================= */

typedef enum
{
    APARSE__PARSE_MODE_NORMAL,
    APARSE__PARSE_MODE_DRY_RUN
} aparse__parse_mode_t;

typedef struct aparse__persistent_state
{
    size_t argc;
    char *const *argv;
    uint16_t *const *utf16_argv;
    const aparse_config_t *config;
    aparse__parse_mode_t parse_mode;
    size_t current_idx;
    size_t depth;
    aparse_stack_frame_t stack[APARSE_MAX_DEPTH];
} aparse__persistent_state_t;

/* ========================================================================= */
/* MARK: Shared internal functions                                           */
/* ========================================================================= */

#define APARSE__ARRSZ(arr) (sizeof((arr)) / sizeof((arr)[0]))

bool aparse__config_is_valid(const aparse_config_t *config);
aparse_error_t aparse__parse_recursive(
        const aparse_argument_t *args,
        const size_t args_count,
        aparse_subcommand_node_t *node,
        aparse__persistent_state_t *persistent,
        aparse_result_t *result);
void aparse__parse_win32_cmdline(
        const char *cmdline,
        char **argv,
        char *args,
        size_t *out_argc,
        size_t *out_charc);

void *aparse__malloc(
        const aparse_config_t *config, 
        const size_t size);

void *aparse__calloc(
        const aparse_config_t *config, 
        const size_t nmemb,
        const size_t size);
        
void *aparse__realloc(
        const aparse_config_t *config, 
        void *ptr, 
        const size_t size);

void aparse__free(
        const aparse_config_t *config, 
        void *ptr);

bool aparse__strequal(
        const char *s1, 
        const char *s2);

#endif /* APARSE_INTERNAL_H */
