cmake_minimum_required(VERSION 3.10)

project(aparse LANGUAGES C)

include(CTest)

option(APARSE_NO_ANSI_ESCAPE "Disable ANSI escape sequences in aparse's output" OFF)
option(APARSE_BUILD_WITH_ASAN "Build aparse with AddressSanitizer" OFF)
option(APARSE_DEBUG_LOGGING "Enable aparse debug logging" OFF)
option(APARSE_BUILD_EXAMPLES "Build aparse's examples" OFF)
option(APARSE_BUILD_TESTS "Build aparse's tests" OFF)
# option(APARSE_LOG_STDOUT "Write aparse log messages to stdout" OFF)

function(target_add_asan target_name)
    if(NOT APARSE_BUILD_WITH_ASAN)
        return()
    endif()

    if(NOT CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        message(FATAL_ERROR
            "AddressSanitizer is not supported by '${CMAKE_C_COMPILER_ID}'")
    endif()

    target_compile_options(${target_name} PRIVATE
        $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:
            -fsanitize=address,leak
            -fno-omit-frame-pointer
        >
    )

    target_link_options(${target_name} PRIVATE
        $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:
            -fsanitize=address,leak
        >
    )
endfunction()

function(target_add_strict_flags target_name)
    if(NOT CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        return()
    endif()

    target_compile_options(${target_name} PRIVATE
        $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:
            -Werror
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wcast-align
            -Wcast-qual
            -Wwrite-strings
            -Wstrict-prototypes
            -Wmissing-prototypes
            -Wshadow
            -Wswitch
            -Wundef
            -Wnull-dereference
            -Wformat=2
            -fdiagnostics-show-option
            -Winit-self
            -Wmissing-include-dirs
            -Wdisabled-optimization
            -Wno-unused-parameter
            -Wno-parentheses
        >
    )
endfunction()

add_library(aparse STATIC 
    src/aparse_argument.c
    src/aparse_scope.c
    src/aparse_array.c
    src/aparse_output.c
    src/aparse_help.c
    src/aparse_completion.c
    src/aparse_bash.c
    src/aparse_powershell.c
    src/aparse_parse.c
    src/aparse_values.c
    src/aparse_utils.c
    src/aparse_enum.c
    src/aparse_encoding.c
    src/aparse.c)

target_include_directories(aparse PUBLIC include)
target_compile_definitions(aparse PRIVATE
    $<$<BOOL:${APARSE_NO_ANSI_ESCAPE}>:APARSE_NO_ANSI_ESCAPE>
    $<$<BOOL:${APARSE_DEBUG_LOGGING}>:APARSE_DEBUG_LOGGING>)
if(UNIX AND NOT APPLE)
    target_compile_definitions(aparse PRIVATE
        _POSIX_C_SOURCE=200809L)
endif()
set_target_properties(aparse PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO)


target_add_asan(aparse)
target_add_strict_flags(aparse)

if(APARSE_BUILD_EXAMPLES)
    add_subdirectory(example)
endif()

if(APARSE_BUILD_TESTS)
    add_subdirectory(tests)
endif()
