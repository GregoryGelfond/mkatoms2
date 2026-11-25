# Test and measurement libraries, fetched and built with this build's compiler and standard library.
include(FetchContent)

FetchContent_Declare(
    Catch2
    URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz
    URL_HASH SHA256=d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d
    DOWNLOAD_NO_PROGRESS TRUE
    SYSTEM
)
FetchContent_MakeAvailable(Catch2)

list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")

# RapidCheck's own build sets C++11 and adds -Wall for its directory, so only its sources are
# fetched (SOURCE_SUBDIR names a directory with no CMakeLists.txt) and the target below builds them.
FetchContent_Declare(
    rapidcheck
    URL https://github.com/emil-e/rapidcheck/archive/2c3c4365aca21ef4e612768fdc95b1ce8b39a651.tar.gz
    URL_HASH SHA256=d7c87d2a728b9cd7adec09aed44f34938cd1b0928b373f9b490c5b2f6d5ab9dc
    DOWNLOAD_NO_PROGRESS TRUE
    SOURCE_SUBDIR sources-only
)
FetchContent_MakeAvailable(rapidcheck)

file(GLOB_RECURSE rapidcheck_sources "${rapidcheck_SOURCE_DIR}/src/*.cpp")
add_library(rapidcheck STATIC ${rapidcheck_sources})
target_include_directories(rapidcheck SYSTEM PUBLIC "${rapidcheck_SOURCE_DIR}/include")

# Google Benchmark, without its own tests, its installation, or its warnings as errors.
set(BENCHMARK_ENABLE_TESTING OFF)
set(BENCHMARK_ENABLE_INSTALL OFF)
set(BENCHMARK_ENABLE_WERROR OFF)
FetchContent_Declare(
    benchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.10.0.tar.gz
    URL_HASH SHA256=acc5c7c0fbed855c4aaa2d7c3c36fb82b0c15c28f4e151e3f679c2fc0aa404af
    DOWNLOAD_NO_PROGRESS TRUE
    SYSTEM
)
FetchContent_MakeAvailable(benchmark)
