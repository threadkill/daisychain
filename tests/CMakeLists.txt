add_executable (daisychain_regression_tests
    regression_tests.cpp
)

target_link_libraries (daisychain_regression_tests PRIVATE daisychain_static)
set_target_properties (daisychain_regression_tests PROPERTIES CXX_VISIBILITY_PRESET "hidden")

add_test (NAME daisychain_regression_tests COMMAND daisychain_regression_tests)
