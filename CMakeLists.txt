cmake_minimum_required(VERSION 3.23...4.0)
project(mkatoms VERSION 3.0.0 LANGUAGES CXX)

include(CMakeDependentOption)

option(
    MKATOMS_DEVELOPMENT
    "Fatal warnings, the g++ 16.2 check, tests, transcript generator, fuzz target and mkatoms 2.20"
    OFF)
cmake_dependent_option(
    MKATOMS_LINK_COMPILATION_DATABASE
    "Make build/compile_commands.json, which the editor reads, a link to this build's" OFF
    "MKATOMS_DEVELOPMENT" OFF)
option(MKATOMS_COVERAGE "Instrument the C++ code to measure its coverage" OFF)
set(MKATOMS_MULL_PLUGIN "" CACHE FILEPATH "Mull's compiler plugin, which builds in every mutant")

# A build given no build type builds Release, under a generator that builds one configuration.
get_property(multiple_configurations GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT multiple_configurations AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "The build type" FORCE)
endif()

if(MKATOMS_DEVELOPMENT AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
   AND NOT CMAKE_CXX_COMPILER_VERSION MATCHES "^16\\.2\\.")
    message(FATAL_ERROR "mkatoms builds with g++ 16.2, not g++ ${CMAKE_CXX_COMPILER_VERSION}")
endif()

# The coverage instrumentation, with records of unused functions only for those of each object's own
# source file, so that a header's function unused in one object cannot displace its executed record.
if(MKATOMS_COVERAGE)
    add_compile_options(
        "$<$<COMPILE_LANGUAGE:CXX>:-fprofile-instr-generate;-fcoverage-mapping>"
        "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-mllvm -limited-coverage-experimental>")
    add_link_options("$<$<LINK_LANGUAGE:CXX>:-fprofile-instr-generate>")
endif()

# Mull's mutants, built in by its plugin, which only Homebrew's clang 23.1 can load.
if(MKATOMS_MULL_PLUGIN)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang"
       OR NOT CMAKE_CXX_COMPILER_VERSION MATCHES "^23\\.1\\.")
        message(FATAL_ERROR "the mutation preset needs Homebrew's clang 23.1, not "
                "${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} at ${CMAKE_CXX_COMPILER}")
    endif()
    if(NOT EXISTS "${MKATOMS_MULL_PLUGIN}")
        message(FATAL_ERROR
                "Mull's plugin is not at ${MKATOMS_MULL_PLUGIN}: pixi run fetch-mull unpacks it")
    endif()
    add_compile_options("-fpass-plugin=${MKATOMS_MULL_PLUGIN}" -grecord-command-line)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(cmake/warnings.cmake)

add_library(mkatoms STATIC
    src/answer_set.cpp
    src/assembler.cpp
    src/assignment.cpp
    src/classify/brace_lines.cpp
    src/classify/clasp_lines.cpp
    src/classify/classifier.cpp
    src/classify/clingcon_lines.cpp
    src/classify/clingo_family.cpp
    src/classify/solver_table.cpp
    src/classify/zetesis_lines.cpp
    src/cost.cpp
    src/entry.cpp
    src/escaped.cpp
    src/io.cpp
    src/refusal.cpp
    src/solver.cpp
    src/term_scanner.cpp
    src/transcribe.cpp
    src/version.cpp
    src/view.cpp
)
target_include_directories(mkatoms PUBLIC include PRIVATE src)
target_compile_features(mkatoms PUBLIC cxx_std_23)
target_compile_definitions(mkatoms PRIVATE MKATOMS_VERSION="${PROJECT_VERSION}")
target_link_libraries(mkatoms PRIVATE mkatoms_warnings)

add_library(mkatoms_cli STATIC app/command.cpp app/command_line.cpp)
target_include_directories(mkatoms_cli PUBLIC app)
target_compile_definitions(mkatoms_cli PRIVATE MKATOMS_VERSION="${PROJECT_VERSION}")
target_link_libraries(mkatoms_cli PUBLIC mkatoms PRIVATE mkatoms_warnings)

add_executable(mkatoms_command app/main.cpp)
set_target_properties(mkatoms_command PROPERTIES OUTPUT_NAME mkatoms)
target_link_libraries(mkatoms_command PRIVATE mkatoms_cli mkatoms_warnings)

include(GNUInstallDirs)
install(TARGETS mkatoms_command RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

if(NOT MKATOMS_DEVELOPMENT)
    return()
endif()

enable_testing()
add_subdirectory(tests)
add_subdirectory(bench)
add_subdirectory(fuzz)

# build/compile_commands.json, a link to this build's compilation database.
if(MKATOMS_LINK_COMPILATION_DATABASE)
    set(editor_database "${PROJECT_SOURCE_DIR}/build/compile_commands.json")
    cmake_path(RELATIVE_PATH CMAKE_BINARY_DIR BASE_DIRECTORY "${PROJECT_SOURCE_DIR}/build"
               OUTPUT_VARIABLE linked_build)
    file(CREATE_LINK "${linked_build}/compile_commands.json" "${editor_database}" SYMBOLIC)
    add_test(NAME "the editor's compilation database is a link to this build's"
             COMMAND sh -c [[test "$(readlink "$0")" = "$1"]] "${editor_database}"
                     "${linked_build}/compile_commands.json")
endif()
