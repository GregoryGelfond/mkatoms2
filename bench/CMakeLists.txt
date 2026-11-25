# The generated transcripts that measure mkatoms, by their shape.
add_library(transcript_shapes STATIC transcript_shapes.cpp)
target_include_directories(transcript_shapes PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(transcript_shapes PRIVATE mkatoms_warnings)

add_executable(generate_transcript generate_transcript.cpp)
target_link_libraries(generate_transcript PRIVATE transcript_shapes mkatoms mkatoms_warnings)

add_executable(stages_bench stages_bench.cpp)
target_include_directories(stages_bench PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(stages_bench PRIVATE
    transcript_shapes mkatoms streaming mkatoms_warnings benchmark::benchmark)

# Runs each stage benchmark once; a benchmark that reports an error fails it.
add_test(NAME "each stage benchmark runs once" COMMAND stages_bench --benchmark_min_time=1x)
set_tests_properties("each stage benchmark runs once" PROPERTIES
    FAIL_REGULAR_EXPRESSION "ERROR OCCURRED" TIMEOUT 60 LABELS bench)
