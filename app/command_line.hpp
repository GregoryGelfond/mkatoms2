#ifndef MKATOMS_COMMAND_LINE_HPP
#define MKATOMS_COMMAND_LINE_HPP

#include "mkatoms/transcribe.hpp"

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

// Reads the arguments after the program's name: help if they ask for it, whatever else they give,
// and otherwise their first usage error, if any, or else their request and options.
[[nodiscard]] std::expected<CommandLine, UsageError>
parse_command_line(std::span<const std::string_view> arguments);

// Returns the usage that --help prints: the synopsis and the options, with the name of each solver
// that --solver takes.
[[nodiscard]] std::string usage_text();

// Returns the line that --version prints: mkatoms and its version.
[[nodiscard]] std::string_view version_text() noexcept;

#endif // MKATOMS_COMMAND_LINE_HPP
