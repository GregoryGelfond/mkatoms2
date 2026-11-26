#include "allocations.hpp"

#include "command.hpp"
#include "mkatoms/io.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "running.hpp"
#include "streaming.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <new>
#include <optional>
#include <ranges>
#include <span>
#include <string>

namespace {

using mkatoms::io_chunk_bytes;
using mkatoms::LineReader;

// Runs out of memory at its first read, keeping how many allocations had been made by then.
class OutOfMemorySource final : public mkatoms::ByteSource {
  public:
    // Throws std::bad_alloc, as an allocation that memory cannot satisfy does.
    [[noreturn]] std::expected<std::size_t, mkatoms::IoFailure>
    read(std::span<char> /*buffer*/) override {
        allocations_before_ = allocations_made();
        throw std::bad_alloc{};
    }

    // Returns how many allocations have been made since memory ran out.
    [[nodiscard]] std::size_t allocations_since() const noexcept {
        return allocations_made() - allocations_before_;
    }

  private:
    std::size_t allocations_before_ = 0;
};

// A standard error that takes what is written to it, or one that fails every write.
enum class StandardError : std::uint8_t { writable, unwritable };

// Returns a stream that stands in for a standard error.
File opened(StandardError standard_error) {
    if (standard_error == StandardError::unwritable) {
        return opened_directory();
    }
    File file{std::tmpfile()};
    REQUIRE(file != nullptr);
    return file;
}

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

TEST_CASE("the diagnostic of exhausted memory is written without allocating") {
    const StandardError standard_error =
        GENERATE(StandardError::writable, StandardError::unwritable);
    CAPTURE(standard_error == StandardError::unwritable);
    const File stream = opened(standard_error);
    OutOfMemorySource input;
    CollectingSink output;
    mkatoms::FileSink diagnostics{*stream};
    static_cast<void>(run_command({}, input, output, diagnostics));
    CHECK(input.allocations_since() == 0);
}

TEST_CASE("a line reader's storage does not grow with its input") {
    CHECK(allocations_to_read(32) == allocations_to_read(4));
}
