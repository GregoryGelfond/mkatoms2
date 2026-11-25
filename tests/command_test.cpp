#include "command.hpp"

#include "allocations.hpp"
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
#include <span>

namespace {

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

} // namespace

TEST_CASE("exhausted memory is diagnosed as out of memory with exit status 4") {
    OutOfMemorySource input;
    CollectingSink output;
    CollectingSink diagnostics;
    CHECK(run_command({}, input, output, diagnostics) == ExitStatus::resource_failure);
    CHECK(diagnostics.bytes() == "mkatoms: out of memory\n");
}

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

TEST_CASE("exhausted memory exits 4 when its diagnostic cannot be written") {
    const File stream = opened(StandardError::unwritable);
    OutOfMemorySource input;
    CollectingSink output;
    mkatoms::FileSink diagnostics{*stream};
    CHECK(run_command({}, input, output, diagnostics) == ExitStatus::resource_failure);
}
