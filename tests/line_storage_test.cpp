#include "mkatoms/io.hpp"

#include "allocations.hpp"
#include "streaming.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <optional>
#include <ranges>
#include <string>

namespace {

using mkatoms::io_chunk_bytes;
using mkatoms::LineReader;

// Returns how many lines a reader gives, up to the end of the input or a read failure.
std::size_t lines_read(LineReader &reader) {
    std::size_t count = 0;
    while (reader.next().value_or(std::nullopt)) {
        ++count;
    }
    return count;
}

// Returns how many allocations a line reader makes reading as many lines of ten bytes as fit in a
// number of reads of io_chunk_bytes.
std::size_t allocations_to_read(std::size_t reads) {
    const std::string line = std::string(9, '0') + "\n";
    const std::size_t lines = reads * io_chunk_bytes / line.size();
    ChunkedSource source{std::views::repeat(line, lines) | std::views::join |
                             std::ranges::to<std::string>(),
                         io_chunk_bytes};
    const std::size_t before = allocations_made();
    LineReader reader{source};
    const std::size_t read = lines_read(reader);
    const std::size_t made = allocations_made() - before;
    REQUIRE(read == lines);
    return made;
}

} // namespace

TEST_CASE("a line reader's storage does not grow with its input") {
    CHECK(allocations_to_read(32) == allocations_to_read(4));
}
