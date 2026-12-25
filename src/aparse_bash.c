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
#include <string.h>
#include <assert.h>

#include "aparse_internal.h"
#include "aparse_output.h"
#include "aparse_completion_priv.h"

static bool aparse__write_bash_quoted(const char *value)
{
    const char *p = value;

    assert(p);

    if(fputc('\'', stdout) == EOF)
        return false;

    while(*p != '\0')
    {
        if(*p == '\'')
        {
            if(fputs("'\\''", stdout) == EOF)
                return false;
        }
        else if(fputc((unsigned char)*p, stdout) == EOF)
        {
            return false;
        }

        ++p;
    }

    return fputc('\'', stdout) != EOF;
}

static unsigned int aparse__completion_function_hash(const char *command)
{
    const unsigned char *p = (const unsigned char *)command;
    unsigned int hash = 2166136261u;

    while(*p != '\0')
    {
        hash ^= (unsigned int)*p++;
        hash *= 16777619u;
    }

    return hash;
}

void aparse__print_bash_completion_script(const aparse_result_t *result)
{
    char program_name[APARSE__PROGRAM_NAME_MAX] = {0};
    const char *command = NULL;
    unsigned int function_hash = 0;

    assert(result);

    command = result->program;
    if(!command || command[0] == '\0')
    {
        aparse_get_program_name(program_name, sizeof(program_name));
        command = program_name;
    }

    if(command[0] == '\0')
    {
        APARSE__ERROR("aparse", "cannot determine completion command name");
        return;
    }

    function_hash = aparse__completion_function_hash(command);

    printf("_aparse_completion_%08x()\n", function_hash);
    fputs("{\n", stdout);
    fputs("    local _aparse_candidate\n", stdout);
    fputs("    COMPREPLY=()\n", stdout);
    fputs("\n", stdout);
    fputs("    while IFS= read -r -d '' _aparse_candidate; do\n", stdout);
    fputs("        COMPREPLY+=(\"$_aparse_candidate\")\n", stdout);
    fputs("    done < <(\n", stdout);
    fputs("        command -- ", stdout);

    if(!aparse__write_bash_quoted(command))
        return;

    fputs(" __complete bash \\\n", stdout);
    fputs("            \"$COMP_CWORD\" \\\n", stdout);
    fputs("            \"$COMP_POINT\" \\\n", stdout);
    fputs("            \"$COMP_LINE\" \\\n", stdout);
    fputs("            \"$COMP_WORDBREAKS\" \\\n", stdout);
    fputs("            \"${COMP_WORDS[@]}\"\n", stdout);
    fputs("    )\n", stdout);
    fputs("\n", stdout);
    fputs("    return 0\n", stdout);
    fputs("}\n", stdout);
    fputs("complete -o default -F _aparse_completion_", stdout);
    printf("%08x", function_hash);
    fputs(" -- ", stdout);

    if(!aparse__write_bash_quoted(command))
        return;

    fputc('\n', stdout);
}

void aparse__print_bash_completion(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_result_t *result,
        const aparse_config_t *config)
{
    aparse__print_completion_candidates(args, args_count, result, config);
}
