#include "running.hpp"
#include "transcribing.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

namespace {

// Runs the recorded-case check with arguments, as the shell spells them.
Run run_check(const std::string &arguments) {
    return run_program("/bin/sh", shell_quoted(RECORDED_CASE_CHECK) + " " + arguments, "/dev/null");
}

// Runs the recorded-case check on a program that a shell script stands in for, which runs with
// MKATOMS naming mkatoms.
Run run_check_on_stand_in(std::string_view script) {
    const TemporaryDirectory directory;
    const std::filesystem::path stand_in = directory.file("mkatoms");
    write_file(stand_in,
               "#!/bin/sh\nMKATOMS=" + shell_quoted(MKATOMS_BINARY) + "\n" + std::string{script});
    std::filesystem::permissions(stand_in, std::filesystem::perms::owner_exec,
                                 std::filesystem::perm_options::add);
    return run_check(shell_quoted(stand_in));
}

} // namespace

TEST_CASE("the recorded-case check passes mkatoms on each selection of every recorded case",
          "[tool]") {
    const Run run = run_check(shell_quoted(MKATOMS_BINARY));
    CHECK(run.exit_status == EXIT_SUCCESS);
    CHECK(run.output == std::to_string(2 * recorded_cases().size()) + " runs as expected\n");
    CHECK(run.diagnostics.empty());
}

TEST_CASE("the recorded-case check fails a program whose output differs", "[tool]") {
    const Run run = run_check_on_stand_in("\"$MKATOMS\" \"$@\" > /dev/null\n");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics.contains("clingo/enumeration, optimal: the output differs\n"));
}

TEST_CASE("the recorded-case check fails a program whose exit status differs", "[tool]") {
    const Run run = run_check_on_stand_in("\"$MKATOMS\" \"$@\"\nexit 0\n");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics.contains("clingo/unknown, optimal: exit status 0, not 1\n"));
}
