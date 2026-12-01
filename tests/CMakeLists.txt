add_subdirectory(deps/greatest)

add_executable(test_ez test_ez.c)
target_link_libraries(test_ez PRIVATE aparse greatest)
set_target_properties(test_ez PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO)
target_add_asan(test_ez)

add_test(NAME test_ez COMMAND test_ez)