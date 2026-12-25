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

static bool aparse__write_powershell_quoted_n(
        const char *value,
        const size_t length)
{
    size_t i = 0;

    assert(value);

    if(fputc('\'', stdout) == EOF)
        return false;

    for(i = 0; i < length; i++)
    {
        if(value[i] == '\'' && fputc('\'', stdout) == EOF)
            return false;

        if(fputc((unsigned char)value[i], stdout) == EOF)
            return false;
    }

    return fputc('\'', stdout) != EOF;
}

static bool aparse__write_powershell_quoted(const char *value)
{
    assert(value);
    return aparse__write_powershell_quoted_n(value, strlen(value));
}

static const char *aparse__powershell_command_basename(const char *command)
{
    const char *basename = command;
    const char *p = command;

    while(*p != '\0')
    {
        if(*p == '/' || *p == '\\')
            basename = p + 1;

        ++p;
    }

    return basename;
}

static bool aparse__write_powershell_command_names(const char *command)
{
    const char *basename = aparse__powershell_command_basename(command);
    const char *extension = strrchr(basename, '.');
    size_t basename_length = strlen(basename);
    size_t stem_length = basename_length;

    if(extension && extension != basename)
        stem_length = (size_t)(extension - basename);

    if(fputs("@(", stdout) == EOF ||
       !aparse__write_powershell_quoted(command))
    {
        return false;
    }

    if(strcmp(command, basename) != 0)
    {
        if(fputs(", ", stdout) == EOF ||
           !aparse__write_powershell_quoted(basename))
        {
            return false;
        }
    }

    if(stem_length != basename_length)
    {
        if(fputs(", ", stdout) == EOF ||
           !aparse__write_powershell_quoted_n(basename, stem_length))
        {
            return false;
        }
    }

    return fputs(")", stdout) != EOF;
}

void aparse__print_powershell_completion_script(const aparse_result_t *result)
{
    char program_name[APARSE__PROGRAM_NAME_MAX] = {0};
    const char *command = NULL;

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

    fputs("$aparseCommand = ", stdout);
    if(!aparse__write_powershell_quoted(command))
        return;

    fputs("\n", stdout);
    fputs("$aparseApplication = Get-Command `\n", stdout);
    fputs("    -Name ([System.Management.Automation.WildcardPattern]::Escape($aparseCommand)) `\n", stdout);
    fputs("    -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1\n", stdout);
    fputs("$aparseExecutablePath = $null\n", stdout);
    fputs("if($null -ne $aparseApplication)\n", stdout);
    fputs("{\n", stdout);
    fputs("    $aparseExecutablePath = $aparseApplication.Path\n", stdout);
    fputs("}\n", stdout);
    fputs("else\n", stdout);
    fputs("{\n", stdout);
    fputs("    try { $aparseExecutablePath = [System.IO.Path]::GetFullPath($aparseCommand) } catch {}\n", stdout);
    fputs("}\n", stdout);
    fputs("if([string]::IsNullOrEmpty($aparseExecutablePath))\n", stdout);
    fputs("{\n", stdout);
    fputs("    throw 'Unable to resolve the executable path for aparse completion.'\n", stdout);
    fputs("}\n", stdout);
    fputs("$aparseExecutablePath = [System.IO.Path]::GetFullPath($aparseExecutablePath)\n", stdout);
    fputs("\n", stdout);

    fputs("$aparseCommandNames = ", stdout);
    if(!aparse__write_powershell_command_names(command))
        return;
    fputs("\n", stdout);
    fputs("$aparseCommandNames += $aparseExecutablePath\n", stdout);
    fputs("\n", stdout);

    fputs("$aparseScriptBlock = {\n", stdout);
    fputs("    param(\n", stdout);
    fputs("        $wordToComplete,\n", stdout);
    fputs("        $commandAst,\n", stdout);
    fputs("        $cursorPosition\n", stdout);
    fputs("    )\n", stdout);
    fputs("\n", stdout);
    fputs("    # The native fallback is global, so only handle this executable.\n", stdout);
    fputs("    $aparseInvokedCommand = $commandAst.GetCommandName()\n", stdout);
    fputs("    if([string]::IsNullOrEmpty($aparseInvokedCommand))\n", stdout);
    fputs("    {\n", stdout);
    fputs("        return\n", stdout);
    fputs("    }\n", stdout);
    fputs("\n", stdout);
    fputs("    $aparseResolvedCommand = Get-Command `\n", stdout);
    fputs("        -Name ([System.Management.Automation.WildcardPattern]::Escape($aparseInvokedCommand)) `\n", stdout);
    fputs("        -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1\n", stdout);
    fputs("    if($null -eq $aparseResolvedCommand)\n", stdout);
    fputs("    {\n", stdout);
    fputs("        return\n", stdout);
    fputs("    }\n", stdout);
    fputs("\n", stdout);
    fputs("    try\n", stdout);
    fputs("    {\n", stdout);
    fputs("        $aparseResolvedPath = [System.IO.Path]::GetFullPath($aparseResolvedCommand.Path)\n", stdout);
    fputs("    }\n", stdout);
    fputs("    catch\n", stdout);
    fputs("    {\n", stdout);
    fputs("        return\n", stdout);
    fputs("    }\n", stdout);
    fputs("\n", stdout);
    fputs("    $aparsePathComparison = [System.StringComparison]::Ordinal\n", stdout);
    fputs("    if([System.IO.Path]::DirectorySeparatorChar -eq [char]92)\n", stdout);
    fputs("    {\n", stdout);
    fputs("        $aparsePathComparison = [System.StringComparison]::OrdinalIgnoreCase\n", stdout);
    fputs("    }\n", stdout);
    fputs("    if(-not [string]::Equals($aparseResolvedPath, $aparseExecutablePath, $aparsePathComparison))\n", stdout);
    fputs("    {\n", stdout);
    fputs("        return\n", stdout);
    fputs("    }\n", stdout);
    fputs("\n", stdout);

    fputs("    $aparseWords = @()\n", stdout);
    fputs("    $elements = $commandAst.CommandElements\n", stdout);
    fputs("    $elementCount = $elements.Count\n", stdout);
    fputs("    $end = 1\n", stdout);
    fputs("\n", stdout);

    fputs("    # Collect only arguments before the cursor. The current word is\n", stdout);
    fputs("    # supplied separately, including an empty word after whitespace.\n", stdout);
    fputs("    for($i = 1; $i -lt $elementCount; $i++)\n", stdout);
    fputs("    {\n", stdout);
    fputs("        $extent = $elements[$i].Extent\n", stdout);
    fputs("\n", stdout);
    fputs("        if($cursorPosition -ge $extent.StartOffset -and\n", stdout);
    fputs("           $cursorPosition -le $extent.EndOffset)\n", stdout);
    fputs("        {\n", stdout);
    fputs("            $end = $i\n", stdout);
    fputs("            break\n", stdout);
    fputs("        }\n", stdout);
    fputs("\n", stdout);
    fputs("        if($extent.EndOffset -lt $cursorPosition)\n", stdout);
    fputs("        {\n", stdout);
    fputs("            $end = $i + 1\n", stdout);
    fputs("            continue\n", stdout);
    fputs("        }\n", stdout);
    fputs("\n", stdout);
    fputs("        if($extent.StartOffset -gt $cursorPosition)\n", stdout);
    fputs("        {\n", stdout);
    fputs("            $end = $i\n", stdout);
    fputs("            break\n", stdout);
    fputs("        }\n", stdout);
    fputs("    }\n", stdout);
    fputs("\n", stdout);

    fputs("    # Preserve the command name and preceding arguments.\n", stdout);
    fputs("    for($i = 0; $i -lt $end; $i++)\n", stdout);
    fputs("    {\n", stdout);
    fputs("        $element = $elements[$i]\n", stdout);
    fputs("        try\n", stdout);
    fputs("        {\n", stdout);
    fputs("            $aparseWords += [string]$element.SafeGetValue()\n", stdout);
    fputs("        }\n", stdout);
    fputs("        catch\n", stdout);
    fputs("        {\n", stdout);
    fputs("            $aparseWords += $element.Extent.Text\n", stdout);
    fputs("        }\n", stdout);
    fputs("    }\n", stdout);
    fputs("\n", stdout);
    fputs("    $aparseWords += [string]$wordToComplete\n", stdout);
    fputs("\n", stdout);

    fputs("    # Candidates are NUL-delimited to preserve spaces and punctuation.\n", stdout);
    fputs("    $previousOutputEncoding = $null\n", stdout);
    fputs("    try { $previousOutputEncoding = [Console]::OutputEncoding } catch {}\n", stdout);
    fputs("    try\n", stdout);
    fputs("    {\n", stdout);
    fputs("        try { [Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false) } catch {}\n", stdout);
    fputs("        $output = @(& $aparseExecutablePath __complete powershell @aparseWords 2>$null) -join \"`n\"\n", stdout);
    fputs("    }\n", stdout);
    fputs("    catch\n", stdout);
    fputs("    {\n", stdout);
    fputs("        return\n", stdout);
    fputs("    }\n", stdout);
    fputs("    finally\n", stdout);
    fputs("    {\n", stdout);
    fputs("        if($null -ne $previousOutputEncoding)\n", stdout);
    fputs("        {\n", stdout);
    fputs("            try { [Console]::OutputEncoding = $previousOutputEncoding } catch {}\n", stdout);
    fputs("        }\n", stdout);
    fputs("    }\n", stdout);
    fputs("\n", stdout);
    fputs("    if([string]::IsNullOrEmpty($output))\n", stdout);
    fputs("    {\n", stdout);
    fputs("        return\n", stdout);
    fputs("    }\n", stdout);
    fputs("\n", stdout);
    fputs("    foreach($candidate in $output.Split([char]0))\n", stdout);
    fputs("    {\n", stdout);
    fputs("        if($candidate.Length -eq 0)\n", stdout);
    fputs("        {\n", stdout);
    fputs("            continue\n", stdout);
    fputs("        }\n", stdout);
    fputs("\n", stdout);
    fputs("        $completionText = $candidate\n", stdout);
    fputs("        if($candidate -notmatch '^[A-Za-z0-9_./\\x5C:=+-]+$')\n", stdout);
    fputs("        {\n", stdout);
    fputs("            $completionText = \"'\" + $candidate.Replace(\"'\", \"''\") + \"'\"\n", stdout);
    fputs("        }\n", stdout);
    fputs("\n", stdout);
    fputs("        [System.Management.Automation.CompletionResult]::new(\n", stdout);
    fputs("            $completionText,\n", stdout);
    fputs("            $candidate,\n", stdout);
    fputs("            [System.Management.Automation.CompletionResultType]::ParameterValue,\n", stdout);
    fputs("            $candidate\n", stdout);
    fputs("        )\n", stdout);
    fputs("    }\n", stdout);
    fputs("}\n", stdout);
    fputs("$aparseScriptBlock = $aparseScriptBlock.GetNewClosure()\n", stdout);
    fputs("\n", stdout);

    fputs("Register-ArgumentCompleter -Native -CommandName $aparseCommandNames `\n", stdout);
    fputs("    -ScriptBlock $aparseScriptBlock\n", stdout);
    fputs("\n", stdout);
    fputs("# Added in PowerShell 7.6-preview.5. This is a single session-wide\n", stdout);
    fputs("# fallback, and the callback above ignores every other executable.\n", stdout);
    fputs("$aparseRegisterCommand = Get-Command Register-ArgumentCompleter\n", stdout);
    fputs("if($aparseRegisterCommand.Parameters.ContainsKey('NativeFallback') -and `\n", stdout);
    fputs("   $env:APARSE_DISABLE_NATIVE_FALLBACK -ne '1')\n", stdout);
    fputs("{\n", stdout);
    fputs("    Register-ArgumentCompleter -NativeFallback -ScriptBlock $aparseScriptBlock\n", stdout);
    fputs("}\n", stdout);
}

void aparse__print_powershell_completion(
        const aparse_argument_t *args,
        const size_t args_count,
        const aparse_result_t *result,
        const aparse_config_t *config)
{
    aparse__print_completion_candidates(args, args_count, result, config);
}
