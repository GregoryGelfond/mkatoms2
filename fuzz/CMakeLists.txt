# The input header of the fuzz target's inputs: the options and the read size that it selects.
add_library(input_header STATIC input_header.cpp)
target_include_directories(input_header PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
                           PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(input_header PUBLIC mkatoms PRIVATE mkatoms_warnings)

# Only clang builds the fuzz target and its seeds.
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    return()
endif()

# Fuzzes transcription with libFuzzer, from seeds made of every recorded transcript.
add_executable(transcribe_fuzz transcribe_fuzz.cpp)
target_link_libraries(transcribe_fuzz PRIVATE input_header mkatoms streaming mkatoms_warnings)
target_link_options(transcribe_fuzz PRIVATE -fsanitize=fuzzer)

# The directory where the fuzzer keeps the inputs it finds.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/corpus")

# Each seed's input header, alone in a file: an options byte that selects the default options and
# recognition, then a read-size byte that selects reads of a whole chunk (0) or of 7 bytes.
set(seed_input_headers "${CMAKE_CURRENT_BINARY_DIR}/seed-input-headers")
file(MAKE_DIRECTORY "${seed_input_headers}")
execute_process(COMMAND printf "\\360\\000" OUTPUT_FILE "${seed_input_headers}/whole-chunks"
                COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND printf "\\360\\007" OUTPUT_FILE "${seed_input_headers}/reads-of-7"
                COMMAND_ERROR_IS_FATAL ANY)

# Each seed is an input header followed by a recorded transcript, byte for byte: every recorded
# transcript with each input header.
set(recorded_cases_directory "${PROJECT_SOURCE_DIR}/tests/transcripts")
file(GLOB recorded_transcripts CONFIGURE_DEPENDS "${recorded_cases_directory}/*/*/output.txt")
file(REMOVE_RECURSE "${CMAKE_CURRENT_BINARY_DIR}/seeds")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/seeds")
foreach(transcript IN LISTS recorded_transcripts)
    cmake_path(GET transcript PARENT_PATH case_directory)
    cmake_path(RELATIVE_PATH case_directory BASE_DIRECTORY "${recorded_cases_directory}"
               OUTPUT_VARIABLE recorded_case)
    string(REPLACE "/" "-" seed_name "${recorded_case}")
    foreach(reads IN ITEMS whole-chunks reads-of-7)
        execute_process(COMMAND "${CMAKE_COMMAND}" -E cat "${seed_input_headers}/${reads}"
                                "${transcript}"
                        OUTPUT_FILE "${CMAKE_CURRENT_BINARY_DIR}/seeds/${seed_name}-${reads}"
                        COMMAND_ERROR_IS_FATAL ANY)
    endforeach()
endforeach()
