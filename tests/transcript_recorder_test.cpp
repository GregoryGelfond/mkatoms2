#include "running.hpp"
#include "transcribing.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <array>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

#include <signal.h> // NOLINT(modernize-deprecated-headers): POSIX declares sigemptyset here
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>

namespace {

// The recorded case of each tree that a test records.
constexpr std::string_view recorded_case = "clingo/case";

// The transcript that the recorded case holds before a recording.
constexpr std::string_view earlier_transcript = "the earlier transcript\n";

// A command that prints part of a transcript, then interrupts its process group, as a terminal's
// interrupt key does.
constexpr std::string_view interrupted_command = "printf 'part of a transcript\\n'\n"
                                                 "kill -INT 0\n"
                                                 "printf 'the rest\\n'\n";

// The shells that the transcript recorder is run with.
constexpr std::array<std::string_view, 4> shells{"/bin/sh", "/bin/dash", "/bin/bash", "/bin/ksh"};

// Returns the path of a file of a tree's recorded case.
std::filesystem::path case_file(const TemporaryDirectory &tree, std::string_view name) {
    return tree.file("tests/transcripts") / recorded_case / name;
}

// Copies the transcript recorder into a tree, beside a recorded case that holds the earlier
// transcript and a command, and returns the copy's path.
std::filesystem::path recorder_in(const TemporaryDirectory &tree, std::string_view command) {
    std::filesystem::create_directories(tree.file("tests/transcripts") / recorded_case);
    write_file(case_file(tree, "output.txt"), earlier_transcript);
    write_file(case_file(tree, "command"), command);
    const std::filesystem::path recorder = tree.file("tools/record-transcripts.sh");
    std::filesystem::create_directories(recorder.parent_path());
    std::filesystem::copy_file(TRANSCRIPT_RECORDER, recorder);
    return recorder;
}

// Returns the shell to run the transcript recorder with, skipping the test where it is missing.
std::string_view generated_shell() {
    const std::string_view shell = GENERATE(from_range(shells));
    if (!std::filesystem::exists(shell)) {
        SKIP("no " << shell);
    }
    return shell;
}

// Runs a shell on the transcript recorder in a process group of its own, with interrupts at their
// default action, and returns its wait status.
int recording_wait_status(std::string_view shell, const std::filesystem::path &recorder) {
    std::string shell_path{shell};
    std::string recorder_path = recorder.string();
    std::string search_path = "PATH=/usr/bin:/bin";
    const std::array<char *, 3> arguments{shell_path.data(), recorder_path.data(), nullptr};
    const std::array<char *, 2> environment{search_path.data(), nullptr};
    sigset_t interrupts{};
    sigset_t none{};
    REQUIRE(sigemptyset(&interrupts) == 0);
    REQUIRE(sigaddset(&interrupts, SIGINT) == 0);
    REQUIRE(sigemptyset(&none) == 0);
    posix_spawnattr_t attributes{};
    REQUIRE(posix_spawnattr_init(&attributes) == 0);
    REQUIRE(posix_spawnattr_setflags(&attributes, static_cast<short>(POSIX_SPAWN_SETPGROUP |
                                                                     POSIX_SPAWN_SETSIGDEF |
                                                                     POSIX_SPAWN_SETSIGMASK)) == 0);
    REQUIRE(posix_spawnattr_setpgroup(&attributes, 0) == 0);
    REQUIRE(posix_spawnattr_setsigdefault(&attributes, &interrupts) == 0);
    REQUIRE(posix_spawnattr_setsigmask(&attributes, &none) == 0);
    pid_t recording = 0;
    const int spawned = posix_spawn(&recording, shell_path.c_str(), nullptr, &attributes,
                                    arguments.data(), environment.data());
    posix_spawnattr_destroy(&attributes);
    REQUIRE(spawned == 0);
    int wait_status = 0;
    REQUIRE(waitpid(recording, &wait_status, 0) == recording);
    return wait_status;
}

} // namespace

TEST_CASE("the transcript recorder keeps what a case's command prints in the case's directory as "
          "its transcript") {
    const std::string_view shell = generated_shell();
    CAPTURE(shell);
    const TemporaryDirectory tree;
    const std::filesystem::path recorder = recorder_in(tree, "cat program.lp\n");
    write_file(case_file(tree, "program.lp"), "a.\n");
    const Run run = run_program(shell, shell_quoted(recorder), "/dev/null");
    CHECK(run.exit_status == EXIT_SUCCESS);
    CHECK(run.diagnostics.empty());
    CHECK(contents_of(case_file(tree, "output.txt")) == "a.\n");
}

TEST_CASE("the transcript recorder keeps what a case's command prints when the command exits with "
          "a nonzero status, as solvers do") {
    const TemporaryDirectory tree;
    const std::filesystem::path recorder = recorder_in(tree, "printf 'SATISFIABLE\\n'\nexit 10\n");
    const Run run = run_program("/bin/sh", shell_quoted(recorder), "/dev/null");
    CHECK(run.exit_status == EXIT_SUCCESS);
    CHECK(contents_of(case_file(tree, "output.txt")) == "SATISFIABLE\n");
}

TEST_CASE("the transcript recorder discards what a case's command writes to standard error") {
    const TemporaryDirectory tree;
    const std::filesystem::path recorder =
        recorder_in(tree, "echo 'a warning' >&2\nprintf 'a transcript\\n'\n");
    CHECK(run_program("/bin/sh", shell_quoted(recorder), "/dev/null").diagnostics.empty());
}

TEST_CASE("an interrupted recording fails") {
    const std::string_view shell = generated_shell();
    CAPTURE(shell);
    const TemporaryDirectory tree;
    CHECK(exit_status_in(recording_wait_status(shell, recorder_in(tree, interrupted_command))) ==
          EXIT_FAILURE);
}

TEST_CASE("an interrupted recording leaves the case's transcript as it was") {
    const std::string_view shell = generated_shell();
    CAPTURE(shell);
    const TemporaryDirectory tree;
    static_cast<void>(recording_wait_status(shell, recorder_in(tree, interrupted_command)));
    CHECK(contents_of(case_file(tree, "output.txt")) == earlier_transcript);
    CHECK_FALSE(std::filesystem::exists(case_file(tree, "output.txt.new")));
}

TEST_CASE("a recording whose command prints nothing fails with a message") {
    const TemporaryDirectory tree;
    const Run run = run_program("/bin/sh", shell_quoted(recorder_in(tree, "true\n")), "/dev/null");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics == std::string{recorded_case} + ": the command printed nothing\n");
}

TEST_CASE("a recording whose command prints nothing leaves the case's transcript as it was") {
    const TemporaryDirectory tree;
    static_cast<void>(
        run_program("/bin/sh", shell_quoted(recorder_in(tree, "true\n")), "/dev/null"));
    CHECK(contents_of(case_file(tree, "output.txt")) == earlier_transcript);
    CHECK_FALSE(std::filesystem::exists(case_file(tree, "output.txt.new")));
}

TEST_CASE("the transcript recorder run through a link from outside its tree fails with a "
          "message") {
    const TemporaryDirectory tree;
    const std::filesystem::path recorder = recorder_in(tree, "printf 'a transcript\\n'\n");
    const TemporaryDirectory elsewhere;
    const std::filesystem::path link = elsewhere.file("record-transcripts.sh");
    std::filesystem::create_symlink(recorder, link);
    const Run run = run_program("/bin/sh", shell_quoted(link), "/dev/null");
    CHECK(run.exit_status == EXIT_FAILURE);
    CHECK(run.diagnostics == link.string() + ": no case has a command under " +
                                 elsewhere.path().string() + "/../tests/transcripts\n");
    CHECK(contents_of(case_file(tree, "output.txt")) == earlier_transcript);
}
