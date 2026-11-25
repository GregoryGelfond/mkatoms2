#include "command.hpp"

#include "printing.hpp" // IWYU pragma: keep
#include "streaming.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("exhausted memory is diagnosed as out of memory with exit status 4") {
    OutOfMemorySource input;
    CollectingSink output;
    CollectingSink diagnostics;
    CHECK(run_command({}, input, output, diagnostics) == ExitStatus::resource_failure);
    CHECK(diagnostics.bytes() == "mkatoms: out of memory\n");
}
