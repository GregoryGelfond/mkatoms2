#include "running.hpp"

#include "transcribing.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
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

int exit_status_in(int wait_status) {
    REQUIRE(WIFEXITED(wait_status));
    return WEXITSTATUS(wait_status);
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
