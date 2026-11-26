include("${PROJECT_SOURCE_DIR}/cmake/test-dependencies.cmake")
include(Catch)

add_subdirectory(oracle)

# The byte sources and sinks that stand in for streams.
add_library(streaming STATIC streaming.cpp)
target_include_directories(streaming PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(streaming PUBLIC mkatoms PRIVATE mkatoms_warnings)

add_executable(mkatoms_tests
    answer_set_test.cpp
    assembler_property_test.cpp
    assembler_test.cpp
    assembling.cpp
    assignment_test.cpp
    brace_lines_test.cpp
    cli_test.cpp
    clingcon_lines_test.cpp
    clasp_lines_test.cpp
    command_line_test.cpp
    cost_test.cpp
    differential_test.cpp
    entry_property_test.cpp
    entry_test.cpp
    escaped_test.cpp
    generate_transcript_test.cpp
    input_header_test.cpp
    io_test.cpp
    measure_test.cpp
    recorded_case_check_test.cpp
    refusal_test.cpp
    running.cpp
    scaling_test.cpp
    separated_test.cpp
    solver_test.cpp
    term_scanner_test.cpp
    transcribe_test.cpp
    transcribing.cpp
    transcript_recorder_test.cpp
    transcripts_test.cpp
    version_test.cpp
    view_test.cpp
    zetesis_lines_test.cpp
)
target_include_directories(mkatoms_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_definitions(mkatoms_tests PRIVATE
    MKATOMS_TRANSCRIPTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/transcripts"
    MKATOMS_BINARY="$<TARGET_FILE:mkatoms_command>"
    MKATOMS220_BINARY="$<TARGET_FILE:mkatoms220>"
    GENERATE_TRANSCRIPT_BINARY="$<TARGET_FILE:generate_transcript>"
    MEASURE_SCRIPT="${PROJECT_SOURCE_DIR}/bench/measure.sh"
    RECORDED_CASE_CHECK="${PROJECT_SOURCE_DIR}/tools/check-recorded-cases.sh"
    TRANSCRIPT_RECORDER="${PROJECT_SOURCE_DIR}/tools/record-transcripts.sh")
add_dependencies(mkatoms_tests mkatoms_command mkatoms220 generate_transcript)
target_link_libraries(mkatoms_tests PRIVATE
    mkatoms mkatoms_cli streaming transcript_shapes input_header mkatoms_warnings
    Catch2::Catch2WithMain rapidcheck)
# A test fails after a minute; the scaling tripwire, after five, and it writes the checks it passes.
# A test's tags are its labels.
catch_discover_tests(mkatoms_tests TEST_SPEC "~[scaling]" ADD_TAGS_AS_LABELS PROPERTIES TIMEOUT 60)
catch_discover_tests(mkatoms_tests TEST_SPEC "[scaling]" EXTRA_ARGS --success ADD_TAGS_AS_LABELS
                     PROPERTIES TIMEOUT 300)

# The tests that count allocations, in a program whose operator new counts them.
add_executable(mkatoms_allocation_tests allocations.cpp command_test.cpp line_storage_test.cpp
               running.cpp transcribing.cpp)
target_include_directories(mkatoms_allocation_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_definitions(mkatoms_allocation_tests PRIVATE
    MKATOMS_TRANSCRIPTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/transcripts")
target_link_libraries(mkatoms_allocation_tests PRIVATE
    mkatoms mkatoms_cli streaming mkatoms_warnings Catch2::Catch2WithMain)
# Memory that libc++ allocates through ASan's operator new returns through this program's delete,
# so ASan's check that each allocation is freed in its own way is off for its tests, whose names
# begin with its prefix.
catch_discover_tests(
    mkatoms_allocation_tests TEST_PREFIX "allocations: " ADD_TAGS_AS_LABELS
    PROPERTIES TIMEOUT 60
               ENVIRONMENT_MODIFICATION "ASAN_OPTIONS=string_append::alloc_dealloc_mismatch=0")

# clang verifies that views outliving an answer set or a cost are diagnosed; g++ has no such check.
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_library(lifetime_bound_check OBJECT EXCLUDE_FROM_ALL lifetime_bound_check.cpp)
    target_link_libraries(lifetime_bound_check PRIVATE mkatoms)
    target_compile_options(lifetime_bound_check PRIVATE -Xclang -verify)
    add_test(NAME "a view outliving its answer set or cost is diagnosed"
             COMMAND "${CMAKE_COMMAND}" --build "${CMAKE_BINARY_DIR}" --target lifetime_bound_check)
endif()
