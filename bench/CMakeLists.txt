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

# Runs the stage benchmarks with a misspelled flag; the run must fail and name the flag.
add_test(NAME "the stage benchmarks refuse a misspelled flag" COMMAND sh -c [[
refusal=$("$0" --benchmark-format=json 2>&1 > /dev/null) && echo "the run succeeded" && exit 1
case $refusal in *"unrecognized command-line flag: --benchmark-format=json"*) exit 0 ;; esac
echo "$refusal"
exit 1]] $<TARGET_FILE:stages_bench>)
set_tests_properties("the stage benchmarks refuse a misspelled flag" PROPERTIES
    TIMEOUT 60 LABELS bench)
