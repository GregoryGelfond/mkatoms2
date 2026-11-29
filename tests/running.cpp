#include "running.hpp"

#include "transcribing.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>

#include <fcntl.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

// The environment of this program, as POSIX declares it.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): POSIX declares it non-const
extern "C" char **environ;

namespace {

// The name of a temporary directory, whose Xs mkdtemp replaces to make it unique.
constexpr std::string_view temporary_directory_name = "mkatoms-test-XXXXXX";

// Makes a new, empty directory for temporary files, and returns its path.
std::filesystem::path new_temporary_directory() {
    std::string path = (std::filesystem::temp_directory_path() / temporary_directory_name).string();
    REQUIRE(::mkdtemp(path.data()) != nullptr);
    return path;
}

// Returns the status that a process exited with, as its wait status states it.
int exit_status_in(int wait_status) {
    REQUIRE(WIFEXITED(wait_status));
    return WEXITSTATUS(wait_status);
}

} // namespace

TemporaryDirectory::TemporaryDirectory() : path_{new_temporary_directory()} {}

TemporaryDirectory::~TemporaryDirectory() {
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
}

std::filesystem::path TemporaryDirectory::file(std::string_view name) const { return path_ / name; }

const std::filesystem::path &TemporaryDirectory::path() const noexcept { return path_; }

File opened_directory() {
    File directory{std::fopen(std::filesystem::temp_directory_path().c_str(), "r")};
    REQUIRE(directory != nullptr);
    return directory;
}

std::string remaining_bytes(std::FILE *file) {
    std::string bytes;
    for (int byte = std::fgetc(file); byte != EOF; byte = std::fgetc(file)) {
        bytes.push_back(static_cast<char>(byte));
    }
    return bytes;
}

void write_file(const std::filesystem::path &path, std::string_view bytes) {
    std::ofstream file{path, std::ios::binary};
    REQUIRE(file.is_open());
    file << bytes;
    file.close();
    REQUIRE_FALSE(file.fail());
}

std::string shell_quoted(const std::filesystem::path &path) {
    return "'" +
           (path.string() | std::views::split('\'') |
            std::views::join_with(std::string_view{"'\\''"}) | std::ranges::to<std::string>()) +
           "'";
}

int exit_status_of(const std::string &command) {
    // NOLINTNEXTLINE(bugprone-command-processor,cert-env33-c): the tests run programs in a shell
    return exit_status_in(std::system(command.c_str()));
}

Run run_program(const std::filesystem::path &program, std::string_view arguments,
                const std::filesystem::path &input) {
    const TemporaryDirectory directory;
    const std::filesystem::path output = directory.file("output");
    const std::filesystem::path diagnostics = directory.file("diagnostics");
    const int exit_status = exit_status_of(
        shell_quoted(program) + " " + std::string{arguments} + " < " + shell_quoted(input) + " > " +
        shell_quoted(output) + " 2> " + shell_quoted(diagnostics));
    return Run{.exit_status = exit_status,
               .output = contents_of(output),
               .diagnostics = contents_of(diagnostics)};
}

Run run_without_its_name(const std::filesystem::path &program, const std::filesystem::path &input) {
    const TemporaryDirectory directory;
    const std::filesystem::path output = directory.file("output");
    const std::filesystem::path diagnostics = directory.file("diagnostics");
    constexpr ::mode_t written_mode = 0600;
    posix_spawn_file_actions_t streams{};
    REQUIRE(posix_spawn_file_actions_init(&streams) == 0);
    REQUIRE(posix_spawn_file_actions_addopen(&streams, STDIN_FILENO, input.c_str(), O_RDONLY, 0) ==
            0);
    REQUIRE(posix_spawn_file_actions_addopen(&streams, STDOUT_FILENO, output.c_str(),
                                             O_WRONLY | O_CREAT | O_TRUNC, written_mode) == 0);
    REQUIRE(posix_spawn_file_actions_addopen(&streams, STDERR_FILENO, diagnostics.c_str(),
                                             O_WRONLY | O_CREAT | O_TRUNC, written_mode) == 0);
    const std::array<char *, 1> empty_argument_vector{nullptr};
    ::pid_t child = 0;
    const int spawned = posix_spawn(&child, program.c_str(), &streams, nullptr,
                                    empty_argument_vector.data(), environ);
    posix_spawn_file_actions_destroy(&streams);
    REQUIRE(spawned == 0);
    int wait_status = 0;
    REQUIRE(::waitpid(child, &wait_status, 0) == child);
    return Run{.exit_status = exit_status_in(wait_status),
               .output = contents_of(output),
               .diagnostics = contents_of(diagnostics)};
}
