cmake_minimum_required(VERSION 4.0)
project(mkatoms VERSION 3.0.0 LANGUAGES CXX)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND NOT CMAKE_CXX_COMPILER_VERSION MATCHES "^16\\.2\\.")
    message(FATAL_ERROR "mkatoms builds with g++ 16.2, not g++ ${CMAKE_CXX_COMPILER_VERSION}")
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
    src/classify/clingo_lines.cpp
    src/classify/dlv_lines.cpp
    src/classify/wasp_lines.cpp
    src/classify/zetesis_lines.cpp
    src/cost.cpp
    src/entry.cpp
    src/io.cpp
    src/refusal.cpp
    src/solver.cpp
    src/term_scanner.cpp
    src/transcribe.cpp
    src/version.cpp
    src/view.cpp
)
target_include_directories(mkatoms PUBLIC include)
target_compile_definitions(mkatoms PRIVATE MKATOMS_VERSION="${PROJECT_VERSION}")
target_link_libraries(mkatoms PRIVATE mkatoms_warnings)

add_library(mkatoms_cli STATIC app/command.cpp app/command_line.cpp app/escaped.cpp)
target_include_directories(mkatoms_cli PUBLIC app)
target_compile_definitions(mkatoms_cli PRIVATE MKATOMS_VERSION="${PROJECT_VERSION}")
target_link_libraries(mkatoms_cli PUBLIC mkatoms PRIVATE mkatoms_warnings)

add_executable(mkatoms_command app/main.cpp)
set_target_properties(mkatoms_command PROPERTIES OUTPUT_NAME mkatoms)
target_link_libraries(mkatoms_command PRIVATE mkatoms_cli mkatoms_warnings)

enable_testing()
add_subdirectory(tests)
add_subdirectory(bench)

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_subdirectory(fuzz)
endif()
