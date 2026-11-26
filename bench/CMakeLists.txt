# The generated transcripts that measure mkatoms, by their shape.
add_library(transcript_shapes STATIC transcript_shapes.cpp)
target_include_directories(transcript_shapes PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(transcript_shapes PRIVATE mkatoms_warnings)

add_executable(generate_transcript generate_transcript.cpp)
target_include_directories(generate_transcript PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(generate_transcript PRIVATE transcript_shapes mkatoms mkatoms_warnings)

add_executable(stages_bench stages_bench.cpp)
target_include_directories(stages_bench PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(stages_bench PRIVATE
    transcript_shapes mkatoms streaming mkatoms_warnings benchmark::benchmark)

# Runs each stage benchmark once.
add_test(NAME "each stage benchmark runs once" COMMAND stages_bench --benchmark_min_time=1x)
# The output that fails the test: a benchmark's error, or the CPU caches' heading, a cache or a CPU
# frequency figure in the console context.
set(stage_benchmark_failure_patterns
    "ERROR OCCURRED" "CPU Caches:" "L[0-9] (Data|Instruction|Unified) " " MHz CPU")
set_tests_properties("each stage benchmark runs once" PROPERTIES
    FAIL_REGULAR_EXPRESSION "${stage_benchmark_failure_patterns}" TIMEOUT 60 LABELS bench)

# Runs one stage benchmark with a context pair; the run must succeed, and its console context must
# keep Google Benchmark's date, its Running, Run on and Load Average lines, and the pair.
add_test(
    NAME "the stage benchmarks keep the date, program, CPU count, load average and context pairs"
    COMMAND sh -c [[
key=machine
value=mkatoms-test
standard_error=$("$0" --benchmark_filter=render/plain --benchmark_min_time=1x \
    "--benchmark_context=$key=$value" 2>&1 > /dev/null) || { echo "the run failed"; exit 1; }
keeps() {
    printf '%s\n' "$standard_error" | grep -q "$@" && return
    echo "no line matches $*"
    printf '%s\n' "$standard_error"
    exit 1
}
keeps -E '^[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}'
keeps -F -x "Running $0"
keeps -E '^Run on \([0-9]+ CPU s?\)$'
keeps -E '^Load Average: [0-9]+\.[0-9]{2}'
keeps -F -x "$key: $value"]] $<TARGET_FILE:stages_bench>)
set_tests_properties(
    "the stage benchmarks keep the date, program, CPU count, load average and context pairs"
    PROPERTIES TIMEOUT 60 LABELS bench)

# Lists the stage benchmarks; the listing must name each of them.
add_test(NAME "the stage benchmarks list each benchmark" COMMAND sh -c [[
listing=$("$0" --benchmark_list_tests) || { echo "the listing failed"; exit 1; }
for name in split_entries/space split_entries/comma_space ClaspLines::classify render/plain \
    render/facts transcribe/many-small transcribe/one-huge transcribe/strings \
    transcribe/optimisation; do
    printf '%s\n' "$listing" | grep -q -x -F "$name" || { echo "no line names $name"; exit 1; }
done]] $<TARGET_FILE:stages_bench>)
set_tests_properties("the stage benchmarks list each benchmark" PROPERTIES TIMEOUT 60 LABELS bench)

# Runs one stage benchmark in CSV, whose context goes to standard error as the console's does; it
# must keep the CPU frequency figure and the CPU caches, which only the console's context loses.
add_test(NAME "the stage benchmarks write the context of another format unchanged" COMMAND sh -c [[
context=$("$0" --benchmark_filter=render/plain --benchmark_min_time=1x --benchmark_format=csv \
    2>&1 > /dev/null) || { echo "the run failed"; exit 1; }
case $context in *" MHz CPU"*"CPU Caches:"*) exit 0 ;; esac
echo "$context"
exit 1]] $<TARGET_FILE:stages_bench>)
set_tests_properties("the stage benchmarks write the context of another format unchanged"
                     PROPERTIES TIMEOUT 60 LABELS bench)

# Runs the stage benchmarks with a misspelled option; the run must fail and name the option.
add_test(NAME "the stage benchmarks fail on a misspelled option" COMMAND sh -c [[
option=--benchmark-format=json
standard_error=$("$0" "$option" 2>&1 > /dev/null) && echo "the run succeeded" && exit 1
case $standard_error in *"unrecognized command-line flag: $option"*) exit 0 ;; esac
echo "$standard_error"
exit 1]] $<TARGET_FILE:stages_bench>)
set_tests_properties("the stage benchmarks fail on a misspelled option" PROPERTIES
    TIMEOUT 60 LABELS bench)
