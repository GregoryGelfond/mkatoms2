#include "command_line.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "refusal.hpp"
#include "running.hpp"
#include "transcribing.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <ranges>
#include <string>
#include <string_view>

#include <pthread.h>
#include <signal.h> // NOLINT(modernize-deprecated-headers): POSIX declares pthread_sigmask here

namespace {

// Returns the shell command that runs mkatoms with arguments.
std::string mkatoms_with(std::string_view arguments) {
    return shell_quoted(MKATOMS_BINARY) + " " + std::string{arguments};
}

// Runs mkatoms with arguments on a file as its standard input, keeping what it writes.
Run run_mkatoms(std::string_view arguments, const std::filesystem::path &input) {
    return run_program(MKATOMS_BINARY, arguments, input);
}

// Runs mkatoms with arguments on a recorded case's transcript.
Run run_on_recorded(std::string_view recorded_case, std::string_view arguments = "") {
    return run_mkatoms(arguments, recorded_file_path(recorded_case, "output.txt"));
}

// How many answer sets of the atom a render to more bytes than a pipe holds.
constexpr std::size_t answer_sets_beyond_a_pipe = 100'000;

// Returns a DLV 2 transcript of answer sets of the atom a, as many as count.
std::string brace_answer_sets_of_a(std::size_t count) {
    return "DLV 2.1.2\n\n" + (std::views::repeat(std::string_view{"{a}\n"}, count) |
                              std::views::join | std::ranges::to<std::string>());
}

// Returns the diagnostic of an I/O failure that states what failed and the reason for an error.
std::string io_diagnostic(std::string_view what, int error) {
    return "mkatoms: " + std::string{what} + ": " + std::strerror(error) + "\n";
}

// What mkatoms gave, written into a pipe whose reader closes it: its exit status, as the shell
// writes it, and its diagnostics.
struct ClosedPipeRun {
    std::string exit_status;
    std::string diagnostics;
};

// Runs mkatoms, after a shell's prelude, on more answer sets than a pipe holds, into a pipe that
// head closes after one line.
ClosedPipeRun run_into_a_closed_pipe(std::string_view prelude) {
    const TemporaryDirectory directory;
    const std::filesystem::path transcript = directory.file("transcript");
    const std::filesystem::path exit_status = directory.file("exit-status");
    const std::filesystem::path diagnostics = directory.file("diagnostics");
    write_file(transcript, brace_answer_sets_of_a(answer_sets_beyond_a_pipe));
    REQUIRE(exit_status_of("{ " + std::string{prelude} + mkatoms_with("") + " < " +
                           shell_quoted(transcript) + " 2> " + shell_quoted(diagnostics) +
                           "; echo $? > " + shell_quoted(exit_status) +
                           "; } | head -n 1 > /dev/null") == 0);
    return ClosedPipeRun{.exit_status = contents_of(exit_status),
                         .diagnostics = contents_of(diagnostics)};
}

// Blocks SIGPIPE in this thread while it lives, so that the processes the thread starts inherit
// the block.
class BlockedSigpipe {
  public:
    BlockedSigpipe() {
        sigset_t sigpipe{};
        sigemptyset(&sigpipe);
        sigaddset(&sigpipe, SIGPIPE);
        REQUIRE(pthread_sigmask(SIG_BLOCK, &sigpipe, &previous_) == 0);
    }

    ~BlockedSigpipe() { static_cast<void>(pthread_sigmask(SIG_SETMASK, &previous_, nullptr)); }
    BlockedSigpipe(const BlockedSigpipe &) = delete;
    BlockedSigpipe(BlockedSigpipe &&) = delete;
    BlockedSigpipe &operator=(const BlockedSigpipe &) = delete;
    BlockedSigpipe &operator=(BlockedSigpipe &&) = delete;

  private:
    sigset_t previous_{};
};

} // namespace

TEST_CASE("a clingo transcript is written one entry per line") {
    const Run run = run_on_recorded("clingo/enumeration");
    CHECK(run.exit_status == 0);
    CHECK(run.output == recorded_file("clingo/enumeration", "expected-optimal.txt"));
    CHECK(run.diagnostics.empty());
}

TEST_CASE("mkatoms run without even its own name transcribes as it does without options") {
    const Run run = run_without_its_name(MKATOMS_BINARY,
                                         recorded_file_path("clingo/enumeration", "output.txt"));
    CHECK(run.exit_status == 0);
    CHECK(run.output == recorded_file("clingo/enumeration", "expected-optimal.txt"));
    CHECK(run.diagnostics.empty());
}

TEST_CASE("the option -x writes every answer set the solver reported") {
    const Run run = run_on_recorded("clingo/opt", "-x");
    CHECK(run.exit_status == 0);
    CHECK(run.output == recorded_file("clingo/opt", "expected-all.txt"));
    CHECK(run.diagnostics.empty());
}

TEST_CASE("an unsatisfiable run writes the no-models line and exits 0") {
    const Run run = run_on_recorded("clingo/unsat");
    CHECK(run.exit_status == 0);
    CHECK(run.output == "*** no models found.\n");
    CHECK(run.diagnostics.empty());
}

TEST_CASE("an unproven optimum exits 1 with its diagnostic") {
    const Run run = run_on_recorded("clingo/opt-limited");
    CHECK(run.exit_status == 1);
    CHECK(run.output == "in(2)\n::endmodel\n");
    CHECK(run.diagnostics == "mkatoms: optimality was not proven\n");
}

TEST_CASE("an inconclusive run exits 1 with the diagnostic of its status") {
    const auto [recorded_case, diagnostic] = GENERATE(table<std::string_view, std::string_view>({
        {"dlv/parse-error", "mkatoms: the solver reached no conclusion\n"},
        {"clingo/unknown", "mkatoms: the solver's result is unknown\n"},
        {"synthetic/truncated", "mkatoms: the input ended inside an answer set\n"},
        {"clingo/time-limit", "mkatoms: the search was cut short\n"},
    }));
    CAPTURE(recorded_case);
    const Run run = run_on_recorded(recorded_case);
    CHECK(run.exit_status == 1);
    CHECK(run.output == recorded_file(recorded_case, "expected-optimal.txt"));
    CHECK(run.diagnostics == diagnostic);
}

TEST_CASE("empty input exits 1 with no solver output") {
    const Run run = run_on_recorded("synthetic/empty-input");
    CHECK(run.exit_status == 1);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == "mkatoms: no solver output\n");
}

TEST_CASE("the program text is refused at line 1 with exit 3") {
    const Run run = run_on_recorded("synthetic/not-solver-output");
    CHECK(run.exit_status == 3);
    CHECK(run.output.empty());
    CHECK(run.diagnostics ==
          "mkatoms: line 1: not the output of a supported solver: a :- not b.\n");
}

TEST_CASE("a refusal with an empty excerpt ends at its description") {
    const TemporaryDirectory directory;
    const std::filesystem::path transcript = directory.file("transcript");
    write_file(transcript, "DLV 2.1.2\n\n{a}\n\n");
    const Run run = run_mkatoms("", transcript);
    CHECK(run.exit_status == 3);
    CHECK(run.diagnostics == "mkatoms: line 4: unrecognised line\n");
}

TEST_CASE("an excerpt holding ESC prints it as an escape") {
    const TemporaryDirectory directory;
    const std::filesystem::path transcript = directory.file("transcript");
    write_file(transcript, "a\x1b[2Jb\n");
    const Run run = run_mkatoms("", transcript);
    CHECK(run.exit_status == 3);
    CHECK(run.diagnostics == R"(mkatoms: line 1: not the output of a supported solver: a\x1b[2Jb)"
                             "\n");
}

TEST_CASE("an excerpt holding a right-to-left override prints it as escapes") {
    const TemporaryDirectory directory;
    const std::filesystem::path transcript = directory.file("transcript");
    write_file(transcript, "a\xE2\x80\xAE"
                           "b\n");
    const Run run = run_mkatoms("", transcript);
    CHECK(run.exit_status == 3);
    CHECK(run.diagnostics ==
          R"(mkatoms: line 1: not the output of a supported solver: a\xe2\x80\xaeb)"
          "\n");
}

TEST_CASE("an excerpt holding a character beyond ASCII prints its bytes as escapes") {
    const TemporaryDirectory directory;
    const std::filesystem::path transcript = directory.file("transcript");
    write_file(transcript, "caf\xC3\xA9\n");
    const Run run = run_mkatoms("", transcript);
    CHECK(run.exit_status == 3);
    CHECK(run.diagnostics == R"(mkatoms: line 1: not the output of a supported solver: caf\xc3\xa9)"
                             "\n");
}

TEST_CASE("a line of more bytes 0x80 than an excerpt holds gives an excerpt of their escapes") {
    const TemporaryDirectory directory;
    const std::filesystem::path transcript = directory.file("transcript");
    write_file(transcript, "Answer: 1 (Time: 0.000s)\n" +
                               std::string(mkatoms::excerpt_bytes + 1, '\x80') + "\n");
    const Run run = run_mkatoms("", transcript);
    CHECK(run.exit_status == 3);
    CHECK(run.diagnostics ==
          "mkatoms: line 2: malformed entry: " +
              (std::views::repeat(std::string_view{R"(\x80)"}, mkatoms::excerpt_bytes) |
               std::views::join | std::ranges::to<std::string>()) +
              "\n");
}

TEST_CASE("a character cut at an excerpt's end prints as the escapes of its bytes before the cut") {
    const TemporaryDirectory directory;
    const std::filesystem::path transcript = directory.file("transcript");
    const std::string before(mkatoms::excerpt_bytes - 1, 'x');
    write_file(transcript, before + "\xC3\xA9\n");
    const Run run = run_mkatoms("", transcript);
    CHECK(run.exit_status == 3);
    CHECK(run.diagnostics ==
          "mkatoms: line 1: not the output of a supported solver: " + before + R"(\xc3)" + "\n");
}

TEST_CASE("a usage error exits 2") {
    const Run run = run_on_recorded("clingo/enumeration", "-q");
    CHECK(run.exit_status == 2);
    CHECK(run.output.empty());
    CHECK(run.diagnostics == "mkatoms: unknown option '-q'\nTry 'mkatoms --help'.\n");
}

TEST_CASE("the option --help prints the usage and exits 0") {
    const Run run = run_on_recorded("clingo/enumeration", "--help");
    CHECK(run.exit_status == 0);
    CHECK(run.output == usage_text());
    CHECK(run.diagnostics.empty());
}

TEST_CASE("the option --version prints mkatoms 3.0.0") {
    const Run run = run_on_recorded("clingo/enumeration", "--version");
    CHECK(run.exit_status == 0);
    CHECK(run.output == "mkatoms 3.0.0\n");
    CHECK(run.diagnostics.empty());
}

TEST_CASE("an input that cannot be read exits 4 with its diagnostic") {
    const TemporaryDirectory directory;
    const Run run = run_mkatoms("", directory.path());
    CHECK(run.exit_status == 4);
    CHECK(run.diagnostics == io_diagnostic("cannot read the input", EISDIR));
}

TEST_CASE("output that cannot be written exits 4 with its diagnostic") {
    const TemporaryDirectory directory;
    const std::filesystem::path diagnostics = directory.file("diagnostics");
    CHECK(exit_status_of(mkatoms_with("--version") + " >&- 2> " + shell_quoted(diagnostics)) == 4);
    CHECK(contents_of(diagnostics) == io_diagnostic("cannot write the output", EBADF));
}

TEST_CASE("a closed downstream pipe ends the run without diagnostics") {
    const TemporaryDirectory directory;
    const std::filesystem::path transcript = directory.file("transcript");
    const std::filesystem::path first_line = directory.file("first-line");
    const std::filesystem::path diagnostics = directory.file("diagnostics");
    write_file(transcript, brace_answer_sets_of_a(answer_sets_beyond_a_pipe));
    REQUIRE(exit_status_of(mkatoms_with("") + " < " + shell_quoted(transcript) + " 2> " +
                           shell_quoted(diagnostics) + " | head -n 1 > " +
                           shell_quoted(first_line)) == 0);
    CHECK(contents_of(first_line) == "a\n");
    CHECK(contents_of(diagnostics).empty());
}

TEST_CASE("a closed downstream pipe, where SIGPIPE is ignored, exits 4 with its diagnostic") {
    const ClosedPipeRun run = run_into_a_closed_pipe("trap '' PIPE; ");
    CHECK(run.exit_status == "4\n");
    CHECK(run.diagnostics == io_diagnostic("cannot write the output", EPIPE));
}

TEST_CASE("a closed downstream pipe, where SIGPIPE is blocked, exits 4 with its diagnostic") {
    const BlockedSigpipe blocked;
    const ClosedPipeRun run = run_into_a_closed_pipe("");
    CHECK(run.exit_status == "4\n");
    CHECK(run.diagnostics == io_diagnostic("cannot write the output", EPIPE));
}
