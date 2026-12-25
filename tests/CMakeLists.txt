cmake_minimum_required(VERSION 3.16)

add_subdirectory(deps/greatest)

function(aparse_add_test NAME)
    set(TEST_NAME "test_${NAME}")

    add_executable(${TEST_NAME} "${TEST_NAME}.c")
    target_include_directories(${TEST_NAME} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(${TEST_NAME} PRIVATE aparse greatest)
    target_add_strict_flags(${TEST_NAME})
    target_add_asan(${TEST_NAME})
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
endfunction()

add_executable(test_runner
    test.c
    test_ez.c
    test_multi.c
    test_win32cmdline.c
    test_completion.c)
target_include_directories(test_runner PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(test_runner PRIVATE aparse greatest)
target_add_asan(test_runner)

aparse_add_test(integer)
aparse_add_test(float)
aparse_add_test(encoding)
aparse_add_test(utf16_string)

add_test(NAME test_runner COMMAND test_runner)

if(CMAKE_VERSION VERSION_LESS 3.12)
    find_package(PythonInterp 3.10 QUIET)
    if(PYTHONINTERP_FOUND)
        set(APARSE_PYTHON_EXECUTABLE "${PYTHON_EXECUTABLE}")
    endif()
else()
    find_package(Python3 3.10 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        set(APARSE_PYTHON_EXECUTABLE "${Python3_EXECUTABLE}")
    endif()
endif()

if(APARSE_PYTHON_EXECUTABLE)
    set(APARSE_AMALGAMATED_HEADER
        "${CMAKE_CURRENT_BINARY_DIR}/aparse-amalgamated.h")
    file(GLOB APARSE_AMALGAMATION_INPUTS
        "${PROJECT_SOURCE_DIR}/src/*.c"
        "${PROJECT_SOURCE_DIR}/src/*.h"
        "${PROJECT_SOURCE_DIR}/include/aparse/*.h"
        "${PROJECT_SOURCE_DIR}/LICENSE")

    add_custom_command(
        OUTPUT "${APARSE_AMALGAMATED_HEADER}"
        COMMAND "${APARSE_PYTHON_EXECUTABLE}"
                "${PROJECT_SOURCE_DIR}/script/amalgamation.py"
                --output "${APARSE_AMALGAMATED_HEADER}"
        DEPENDS
            "${PROJECT_SOURCE_DIR}/script/amalgamation.py"
            ${APARSE_AMALGAMATION_INPUTS}
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        VERBATIM)

    add_executable(amalgamation_smoke
        test_amalgamation.c
        "${APARSE_AMALGAMATED_HEADER}")
    target_include_directories(amalgamation_smoke PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}")
    set_target_properties(amalgamation_smoke PROPERTIES
        C_STANDARD 11
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO)
    if(UNIX)
        target_link_libraries(amalgamation_smoke PRIVATE m)
    endif()
    add_test(NAME amalgamation_smoke COMMAND amalgamation_smoke)
else()
    message(STATUS "Skipping amalgamation test: Python 3.10+ not found")
endif()
