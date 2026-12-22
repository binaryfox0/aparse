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

#ifndef APARSE_OUTPUT_H
#define APARSE_OUTPUT_H

#include "aparse_compiler.h"

/* ========================================================================= */
/* MARK: Portability                                                         */
/* ========================================================================= */

#ifndef APARSE_NO_ANSI_ESCAPE
#    if defined(_WIN32) && !defined(__CYGWIN__)
#        if defined(NTDDI_VERSION) && (NTDDI_VERSION >= NTDDI_WIN10_TH2)
#            define APARSE__ANSI_ESCAPE(x) x
#        else
#            define APARSE__ANSI_ESCAPE(x) ""
#        endif
#    else
#        define APARSE__ANSI_ESCAPE(x) x
#    endif
#else
#    define APARSE__ANSI_ESCAPE(x) ""
#endif

#define APARSE__NULL_TO_EMPTY(x) ((x) ? (x) : "")

/* ========================================================================= */
/* MARK: Output configuration                                                */
/* ========================================================================= */

#ifndef APARSE_PRINT_TO_STDOUT
#    define APARSE__STREAM stderr
#else
#    define APARSE__STREAM stdout
#endif

#define APARSE__PROGRAM_NAME_MAX       256
#define APARSE__DEFAULT_HELP_POSITION  24

/* ========================================================================= */
/* MARK: Colors                                                              */
/* ========================================================================= */

#define APARSE__COLOR_DEFAULT       "\x1b[0m"
#define APARSE__COLOR_GREEN         "\x1b[32m"
#define APARSE__COLOR_YELLOW        "\x1b[33m"
#define APARSE__COLOR_CYAN          "\x1b[36m"
#define APARSE__COLOR_BOLD_RED      "\x1b[1;31m"
#define APARSE__COLOR_BOLD_GREEN    "\x1b[1;32m"
#define APARSE__COLOR_BOLD_YELLOW   "\x1b[1;33m"
#define APARSE__COLOR_BOLD_BLUE     "\x1b[1;34m"
#define APARSE__COLOR_BOLD_MAGENTA  "\x1b[1;35m"
#define APARSE__COLOR_BOLD_CYAN     "\x1b[1;36m"

#define APARSE__COLORIZE(color, str) \
    APARSE__ANSI_ESCAPE(color) str APARSE__ANSI_ESCAPE(APARSE__COLOR_DEFAULT)

/* ========================================================================= */
/* MARK: Logging                                                             */
/* ========================================================================= */

void aparse__log_prefix(
        const char *source,
        const char *type);

APARSE__PRINTF(3, 4) void aparse__log(
        const char *source,
        const char *type,
        APARSE__PRINTF_FMT const char *fmt,
        ...);

#define APARSE__DEBUG_LABEL \
    APARSE__COLORIZE(APARSE__COLOR_BOLD_CYAN, "debug")
#define APARSE__INFO_LABEL \
    APARSE__COLORIZE(APARSE__COLOR_BOLD_BLUE, "info")
#define APARSE__WARN_LABEL \
    APARSE__COLORIZE(APARSE__COLOR_BOLD_YELLOW, "warn")
#define APARSE__ERROR_LABEL \
    APARSE__COLORIZE(APARSE__COLOR_BOLD_RED, "error")

#ifdef APARSE_DEBUG_LOGGING
#    define APARSE__DEBUG(...) \
        aparse__log("aparse", APARSE__DEBUG_LABEL, __VA_ARGS__)
#else
#    define APARSE__DEBUG(...)
#endif

#define APARSE__INFO(source, ...) \
    aparse__log(source, APARSE__INFO_LABEL, __VA_ARGS__)

#define APARSE__WARN(source, ...) \
    aparse__log(source, APARSE__WARN_LABEL, __VA_ARGS__)

#define APARSE__ERROR(source, ...) \
    aparse__log(source, APARSE__ERROR_LABEL, __VA_ARGS__)

/* ========================================================================= */
/* MARK: Output                                                              */
/* ========================================================================= */

int aparse__puts(
        void *file,
        const char *str);

void aparse__set_color(
        void *file,
        const char *color);

int aparse__put_colored(
        void *file,
        const char *color,
        const char *str);

int aparse__pad(
        void *file,
        const int count);

int aparse__get_terminal_width(void);

#endif /* APARSE_OUTPUT_H */
