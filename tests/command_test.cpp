#include "command.hpp"

#include "mkatoms/io.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "running.hpp"
#include "streaming.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <expected>
#include <new>
#include <span>

namespace {

// Runs out of memory at its first read.
class OutOfMemorySource final : public mkatoms::ByteSource {
  public:
    // Throws std::bad_alloc, as an allocation that memory cannot satisfy does.
    [[noreturn]] std::expected<std::size_t, mkatoms::IoFailure>
    read(std::span<char> /*buffer*/) override {
        throw std::bad_alloc{};
    }
};

} // namespace

TEST_CASE("exhausted memory is diagnosed as out of memory with exit status 4") {
    OutOfMemorySource input;
    CollectingSink output;
    CollectingSink diagnostics;
    CHECK(run_command({}, input, output, diagnostics) == ExitStatus::resource_failure);
    CHECK(diagnostics.bytes() == "mkatoms: out of memory\n");
}

TEST_CASE("exhausted memory exits 4 when its diagnostic cannot be written") {
    const File stream = opened_directory();
    OutOfMemorySource input;
    CollectingSink output;
    mkatoms::FileSink diagnostics{*stream};
    CHECK(run_command({}, input, output, diagnostics) == ExitStatus::resource_failure);
}
