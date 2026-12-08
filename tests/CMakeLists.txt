add_subdirectory(deps/greatest)

add_executable(test_runner test.c test_ez.c test_win32cmdline.c)
target_link_libraries(test_runner PRIVATE aparse greatest)
target_include_directories(test_runner PRIVATE ${PROJECT_SOURCE_DIR}/src)
set_target_properties(test_runner PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO)
target_add_asan(test_runner)

add_test(NAME test_runner COMMAND test_runner)