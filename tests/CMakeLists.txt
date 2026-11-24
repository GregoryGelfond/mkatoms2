include("${PROJECT_SOURCE_DIR}/cmake/test-dependencies.cmake")
include(Catch)

add_executable(mkatoms_tests version_test.cpp)
target_link_libraries(mkatoms_tests PRIVATE mkatoms mkatoms_warnings Catch2::Catch2WithMain)
catch_discover_tests(mkatoms_tests)
