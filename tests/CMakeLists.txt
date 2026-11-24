include("${PROJECT_SOURCE_DIR}/cmake/test-dependencies.cmake")
include(Catch)

add_executable(mkatoms_tests
    answer_set_test.cpp
    assignment_test.cpp
    cost_test.cpp
    entry_property_test.cpp
    entry_test.cpp
    refusal_test.cpp
    version_test.cpp
)
target_link_libraries(mkatoms_tests PRIVATE mkatoms mkatoms_warnings Catch2::Catch2WithMain rapidcheck)
catch_discover_tests(mkatoms_tests)
