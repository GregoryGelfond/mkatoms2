# Fuzzes transcription with libFuzzer, from seeds made of every recorded transcript.
add_executable(transcribe_fuzz transcribe_fuzz.cpp)
target_link_libraries(transcribe_fuzz PRIVATE mkatoms streaming mkatoms_warnings)
target_link_options(transcribe_fuzz PRIVATE -fsanitize=fuzzer)

# The directory where the fuzzer keeps the inputs it finds.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/corpus")

# The byte that selects the default options and recognition, alone in a file.
set(default_options_byte "${CMAKE_CURRENT_BINARY_DIR}/default-options-byte")
file(WRITE "${default_options_byte}" "`")

# Each seed is the default options byte followed by a recorded transcript, byte for byte.
set(recorded_cases_directory "${PROJECT_SOURCE_DIR}/tests/transcripts")
file(GLOB recorded_transcripts CONFIGURE_DEPENDS "${recorded_cases_directory}/*/*/output.txt")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/seeds")
foreach(transcript IN LISTS recorded_transcripts)
    cmake_path(GET transcript PARENT_PATH case_directory)
    cmake_path(RELATIVE_PATH case_directory BASE_DIRECTORY "${recorded_cases_directory}"
               OUTPUT_VARIABLE recorded_case)
    string(REPLACE "/" "-" seed_name "${recorded_case}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E cat "${default_options_byte}" "${transcript}"
                    OUTPUT_FILE "${CMAKE_CURRENT_BINARY_DIR}/seeds/${seed_name}"
                    COMMAND_ERROR_IS_FATAL ANY)
endforeach()
