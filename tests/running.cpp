#include "running.hpp"

#include "transcribing.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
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

std::string shell_quoted(const std::filesystem::path &path) {
    return "'" +
           (path.string() | std::views::split('\'') |
            std::views::join_with(std::string_view{"'\\''"}) | std::ranges::to<std::string>()) +
           "'";
}

int exit_status_of(const std::string &command) {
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
    return Run{exit_status, contents_of(output), contents_of(diagnostics)};
}
