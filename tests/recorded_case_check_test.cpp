#include "running.hpp"
#include "transcribing.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

namespace {

// The usage that the recorded-case check writes for a command line that is not one program.
constexpr std::string_view usage = "usage: sh tools/check-recorded-cases.sh MKATOMS\n";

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

TEST_CASE("the recorded-case check passes mkatoms on each selection of every recorded case") {
    const Run run = run_check(shell_quoted(MKATOMS_BINARY));
    CHECK(run.exit_status == EXIT_SUCCESS);
    CHECK(run.output == std::to_string(2 * recorded_cases().size()) + " runs as expected\n");
    CHECK(run.diagnostics.empty());
}

TEST_CASE("the recorded-case check fails a program whose output differs") {
    const Run run = run_check_on_stand_in("\"$MKATOMS\" \"$@\" > /dev/null\n");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics.contains("clingo/enumeration, optimal: the output differs\n"));
}

TEST_CASE("the recorded-case check fails a program whose exit status differs") {
    const Run run = run_check_on_stand_in("\"$MKATOMS\" \"$@\"\nexit 0\n");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics.contains("clingo/unknown, optimal: exit status 0, not 1\n"));
}

TEST_CASE("the recorded-case check fails a program whose refusal names another line") {
    const Run run = run_check_on_stand_in("\"$MKATOMS\" \"$@\" 2> /dev/null\n"
                                          "status=$?\n"
                                          "echo 'mkatoms: line 0: refused' >&2\n"
                                          "exit $status\n");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics.contains(
        "synthetic/not-solver-output, optimal: the refusal is not at line 1\n"));
}

TEST_CASE("the recorded-case check fails a program whose refusal is of another kind") {
    const Run run = run_check_on_stand_in("\"$MKATOMS\" \"$@\" 2> /dev/null\n"
                                          "status=$?\n"
                                          "echo 'mkatoms: line 1: unrecognised line' >&2\n"
                                          "exit $status\n");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics.contains(
        "synthetic/not-solver-output, optimal: the refusal is not unrecognised_input\n"));
}

TEST_CASE("the recorded-case check fails a program whose inconclusive run states another status") {
    const Run run = run_check_on_stand_in(
        "\"$MKATOMS\" \"$@\" 2> /dev/null\n"
        "status=$?\n"
        "[ \"$status\" -ne 1 ] || echo 'mkatoms: the search was cut short' >&2\n"
        "exit $status\n");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics.contains(
        "clingo/unknown, optimal: the diagnostic is not the one that unknown calls for\n"));
}

TEST_CASE("the recorded-case check fails a program that writes a diagnostic of a conclusive run") {
    const Run run =
        run_check_on_stand_in("\"$MKATOMS\" \"$@\"\n"
                              "status=$?\n"
                              "[ \"$status\" -ne 0 ] || echo 'mkatoms: a diagnostic' >&2\n"
                              "exit $status\n");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics.contains(
        "clingo/enumeration, optimal: the diagnostic is not the one that conclusive calls for\n"));
}

TEST_CASE("the recorded-case check fails on anything but one program") {
    const std::string_view arguments = GENERATE(as<std::string_view>{}, "", "mkatoms mkatoms");
    CAPTURE(arguments);
    const Run run = run_check(std::string{arguments});
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == usage);
}
