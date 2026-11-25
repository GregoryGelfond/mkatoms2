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

# Runs each stage benchmark once.
add_test(NAME "each stage benchmark runs once" COMMAND stages_bench --benchmark_min_time=1x)
# The output that fails the run: a benchmark's error, or the CPU caches' heading, a cache or a CPU
# frequency figure in the console context.
set(stage_benchmark_failure_patterns
    "ERROR OCCURRED" "CPU Caches:" "L[0-9] (Data|Instruction|Unified) " " MHz CPU")
set_tests_properties("each stage benchmark runs once" PROPERTIES
    FAIL_REGULAR_EXPRESSION "${stage_benchmark_failure_patterns}" TIMEOUT 60 LABELS bench)

# Runs the stage benchmarks with a misspelled option; the run must fail and name the option.
add_test(NAME "the stage benchmarks fail on a misspelled option" COMMAND sh -c [[
option=--benchmark-format=json
standard_error=$("$0" "$option" 2>&1 > /dev/null) && echo "the run succeeded" && exit 1
case $standard_error in *"unrecognized command-line flag: $option"*) exit 0 ;; esac
echo "$standard_error"
exit 1]] $<TARGET_FILE:stages_bench>)
set_tests_properties("the stage benchmarks fail on a misspelled option" PROPERTIES
    TIMEOUT 60 LABELS bench)
