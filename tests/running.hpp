#ifndef MKATOMS_TESTS_RUNNING_HPP
#define MKATOMS_TESTS_RUNNING_HPP

#include "mkatoms/lifetime.hpp"

#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

// A directory of temporary files, removed with its files when it goes.
class TemporaryDirectory {
  public:
    // Makes a new, empty directory.
    TemporaryDirectory();

    // Removes the directory and its files.
    ~TemporaryDirectory();
    TemporaryDirectory(const TemporaryDirectory &) = delete;
    TemporaryDirectory(TemporaryDirectory &&) = delete;
    TemporaryDirectory &operator=(const TemporaryDirectory &) = delete;
    TemporaryDirectory &operator=(TemporaryDirectory &&) = delete;

    // Returns the path of a file in the directory.
    [[nodiscard]] std::filesystem::path file(std::string_view name) const;

    // Returns the path of the directory.
    [[nodiscard]] const std::filesystem::path &path() const noexcept MKATOMS_LIFETIME_BOUND;

  private:
    std::filesystem::path path_;
};

// Closes a C stream.
struct Closing {
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory): closes the stream its unique_ptr owns
    void operator()(std::FILE *file) const noexcept { static_cast<void>(std::fclose(file)); }
};

// A C stream, closed when it goes.
using File = std::unique_ptr<std::FILE, Closing>;

// Returns a directory opened as a stream, which can be neither read nor written.
File opened_directory();

// What a run of a program gave: its exit status, and what it wrote to standard output and to
// standard error.
struct Run {
    int exit_status;
    std::string output;
    std::string diagnostics;
};

// Writes bytes to a new file.
void write_file(const std::filesystem::path &path, std::string_view bytes);

// Returns a path quoted for the shell.
std::string shell_quoted(const std::filesystem::path &path);

// Returns the status that a process exited with, as its wait status states it.
int exit_status_in(int wait_status);

// Runs a shell command, and returns the status it exits with.
int exit_status_of(const std::string &command);

// Runs a program with arguments on a file as its standard input, keeping what it writes.
Run run_program(const std::filesystem::path &program, std::string_view arguments,
                const std::filesystem::path &input);

// Runs a program with no arguments, not even its name, in this program's environment, on a file as
// its standard input, keeping what it writes.
Run run_without_arguments(const std::filesystem::path &program, const std::filesystem::path &input);

#endif // MKATOMS_TESTS_RUNNING_HPP
