#include "command_line.hpp"
#include "mkatoms/lifetime.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "transcribing.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>

#include <sys/wait.h>
#include <unistd.h>

namespace {

// The name of a temporary directory, whose Xs mkdtemp replaces to make it unique.
constexpr std::string_view temporary_directory_name = "mkatoms-test-XXXXXX";

// Makes a new, empty directory for temporary files, and returns its path.
std::filesystem::path new_temporary_directory() {
    std::string path = (std::filesystem::temp_directory_path() / temporary_directory_name).string();
    REQUIRE(::mkdtemp(path.data()) != nullptr);
    return path;
}

// A directory of temporary files, removed with its files when it goes.
class TemporaryDirectory {
  public:
    // Makes a new, empty directory.
    TemporaryDirectory() : path_{new_temporary_directory()} {}

    // Removes the directory and its files.
    ~TemporaryDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    TemporaryDirectory(const TemporaryDirectory &) = delete;
    TemporaryDirectory(TemporaryDirectory &&) = delete;
    TemporaryDirectory &operator=(const TemporaryDirectory &) = delete;
    TemporaryDirectory &operator=(TemporaryDirectory &&) = delete;

    // Returns the path of a file in the directory.
    [[nodiscard]] std::filesystem::path file(std::string_view name) const { return path_ / name; }

    // Returns the path of the directory.
    [[nodiscard]] const std::filesystem::path &path() const noexcept MKATOMS_LIFETIME_BOUND {
        return path_;
    }

  private:
    std::filesystem::path path_;
};

// What a run of mkatoms gave: its exit status, and what it wrote to standard output and to
// standard error.
struct Run {
    int exit_status;
    std::string output;
    std::string diagnostics;
};

// Returns a path quoted for the shell.
std::string shell_quoted(const std::filesystem::path &path) {
    return "'" +
           (path.string() | std::views::split('\'') |
            std::views::join_with(std::string_view{"'\\''"}) | std::ranges::to<std::string>()) +
           "'";
}

// Returns the bytes of a file.
std::string contents_of(const std::filesystem::path &path) {
    std::ifstream file{path, std::ios::binary};
    REQUIRE(file.is_open());
    return std::string(std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{});
}

// Writes bytes to a new file.
void write_file(const std::filesystem::path &path, std::string_view bytes) {
    std::ofstream file{path, std::ios::binary};
    REQUIRE(file.is_open());
    file << bytes;
    file.close();
    REQUIRE_FALSE(file.fail());
}

// Returns the status that a process exited with, as its wait status states it.
int exit_status_in(int wait_status) {
    REQUIRE(WIFEXITED(wait_status));
    return WEXITSTATUS(wait_status);
}

// Runs a shell command, and returns the status it exits with.
int exit_status_of(const std::string &command) {
    return exit_status_in(std::system(command.c_str()));
}

// Returns the shell command that runs mkatoms with arguments.
std::string mkatoms_with(std::string_view arguments) {
    return shell_quoted(MKATOMS_BINARY) + " " + std::string{arguments};
}

// Runs mkatoms with arguments on a file as its standard input, keeping what it writes.
Run run_mkatoms(std::string_view arguments, const std::filesystem::path &input) {
    const TemporaryDirectory directory;
    const std::filesystem::path output = directory.file("output");
    const std::filesystem::path diagnostics = directory.file("diagnostics");
    const int exit_status =
        exit_status_of(mkatoms_with(arguments) + " < " + shell_quoted(input) + " > " +
                       shell_quoted(output) + " 2> " + shell_quoted(diagnostics));
    return Run{exit_status, contents_of(output), contents_of(diagnostics)};
}

// Returns the path of a recorded case's transcript, such as clingo/opt's.
std::filesystem::path recorded_transcript(std::string_view recorded_case) {
    return std::filesystem::path{MKATOMS_TRANSCRIPTS_DIR} / recorded_case / "output.txt";
}

// Runs mkatoms with arguments on a recorded case's transcript.
Run run_on_recorded(std::string_view recorded_case, std::string_view arguments = "") {
    return run_mkatoms(arguments, recorded_transcript(recorded_case));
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

} // namespace

TEST_CASE("a clingo transcript is written one entry per line") {
    const Run run = run_on_recorded("clingo/enumeration");
    CHECK(run.exit_status == 0);
    CHECK(run.output == recorded_file("clingo/enumeration", "expected-optimal.txt"));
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
