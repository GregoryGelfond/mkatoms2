#ifndef MKATOMS_COMMAND_HPP
#define MKATOMS_COMMAND_HPP

#include "io.hpp"
#include "transcribe.hpp"

#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>

// What a command line asks: to transcribe standard input, or to print the usage or the version.
enum class Request : std::uint8_t { transcribe, help, version };

// A command line as read: its request, and the options of the transcription it asks for.
struct CommandLine {
    Request request = Request::transcribe;
    mkatoms::Options options;

    friend bool operator==(const CommandLine &, const CommandLine &) = default;
};

// A command line that mkatoms cannot read, with the message that says why.
struct UsageError {
    std::string message;

    friend bool operator==(const UsageError &, const UsageError &) = default;
};

// How the command ends, as its exit status.
enum class ExitStatus : std::uint8_t {
    success = 0,          // a conclusive run, or the usage or the version text printed
    inconclusive = 1,     // an inconclusive run, whose diagnostic names what it lacks
    usage_error = 2,      // a command line that the command cannot read
    refused = 3,          // a refused transcript, whose output written before must not be trusted
    resource_failure = 4, // a stream that cannot be read or written, or memory exhausted
};

// Reads the arguments after the program's name: help if they ask for it, whatever else they give,
// and otherwise their first usage error, if any, or else their request and options.
[[nodiscard]] std::expected<CommandLine, UsageError>
parse_command_line(std::span<const std::string_view> arguments);

// Returns the usage that --help prints: the synopsis and the options, with the name of each solver
// that --solver takes.
[[nodiscard]] std::string usage_text();

// Returns the line that --version prints: mkatoms and its version.
[[nodiscard]] std::string_view version_text() noexcept;

// Runs the command on the arguments after the program's name, answering their request from input to
// output and writing any diagnostic to diagnostics; returns the command's exit status.
[[nodiscard]] ExitStatus run_command(std::span<const char *const> arguments,
                                     mkatoms::ByteSource &input, mkatoms::ByteSink &output,
                                     mkatoms::ByteSink &diagnostics);

#endif // MKATOMS_COMMAND_HPP
