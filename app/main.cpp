#include "command_line.hpp"
#include "escaped.hpp"

#include "mkatoms/assembler.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/transcribe.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

// How a run of mkatoms ends, as its exit status.
enum class ExitStatus : std::uint8_t {
    success = 0,      // a conclusive run, or the usage or the version text printed
    inconclusive = 1, // an inconclusive run, whose diagnostic names what it lacks
    usage_error = 2,
    refused = 3,
    io_failure = 4,
};

// What begins each diagnostic.
constexpr std::string_view diagnostic_prefix = "mkatoms: ";

// The line that follows the diagnostic of a usage error.
constexpr std::string_view help_hint = "Try 'mkatoms --help'.";

#if defined(__clang__)
#pragma clang diagnostic push
// main receives its argc arguments in argv.
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage-in-container"
#endif

// Returns the arguments of the command line, without the program's name.
std::vector<std::string_view> arguments_of(int argc, char **argv) {
    return std::span{argv, static_cast<std::size_t>(argc)} | std::views::drop(1) |
           std::ranges::to<std::vector<std::string_view>>();
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Writes a diagnostic to standard error, if it can.
void diagnose(std::string_view message) {
    mkatoms::FileSink errors{*stderr};
    static_cast<void>(errors.write(std::string{diagnostic_prefix} + std::string{message} + "\n"));
}

// Returns what an inconclusive run lacks, as its diagnostic names it; none for a conclusive run.
std::optional<std::string_view> missing_from(const mkatoms::Report &report) noexcept {
    switch (report.outcome.status) {
    case mkatoms::Status::conclusive:
        return std::nullopt;
    case mkatoms::Status::no_conclusion:
        return report.solver ? "the solver reached no conclusion" : "no solver output";
    case mkatoms::Status::unknown:
        return "the solver's result is unknown";
    case mkatoms::Status::truncated:
        return "the input ended inside an answer set";
    case mkatoms::Status::cut_short:
        return "the search was cut short";
    case mkatoms::Status::optimality_unproven:
        return "optimality was not proven";
    }
    std::unreachable();
}

// Returns a refusal's diagnostic: its line, the description of its kind, and its excerpt, escaped,
// if any.
std::string refusal_message(const mkatoms::Refusal &refusal) {
    const std::string located = "line " + std::to_string(refusal.line) + ": " +
                                std::string{mkatoms::describe(refusal.kind)};
    return refusal.excerpt.empty() ? located : located + ": " + escaped(refusal.excerpt);
}

// Diagnoses what a report lacks, if anything, and returns the status the run ends with.
ExitStatus end_with(const mkatoms::Report &report) {
    const std::optional<std::string_view> missing = missing_from(report);
    if (!missing) {
        return ExitStatus::success;
    }
    diagnose(*missing);
    return ExitStatus::inconclusive;
}

// Diagnoses a refusal, and returns the status the run ends with.
ExitStatus end_with(const mkatoms::Refusal &refusal) {
    diagnose(refusal_message(refusal));
    return ExitStatus::refused;
}

// Diagnoses an I/O failure, and returns the status the run ends with.
ExitStatus end_with(const mkatoms::IoFailure &failure) {
    diagnose(failure.what);
    return ExitStatus::io_failure;
}

// Diagnoses a usage error, pointing to the help, and returns the status the run ends with.
ExitStatus end_with(const UsageError &error) {
    diagnose(error.message + "\n" + std::string{help_hint});
    return ExitStatus::usage_error;
}

// Transcribes standard input to standard output, and returns the status the run ends with.
ExitStatus transcribe_standard_input(const mkatoms::Options &options) {
    mkatoms::FileSource input{*stdin};
    mkatoms::FileSink output{*stdout};
    const std::expected<mkatoms::Report, mkatoms::Failure> transcribed =
        mkatoms::transcribe(input, output, options);
    if (!transcribed) {
        return std::visit([](const auto &failure) { return end_with(failure); },
                          transcribed.error());
    }
    return end_with(*transcribed);
}

// Writes text to standard output, and returns the status the run ends with.
ExitStatus print(std::string_view text) {
    mkatoms::FileSink output{*stdout};
    const std::expected<void, mkatoms::IoFailure> written = output.write(text);
    return written ? ExitStatus::success : end_with(written.error());
}

// Answers a command line's request, and returns the status the run ends with.
ExitStatus answer(const CommandLine &command_line) {
    switch (command_line.request) {
    case Request::transcribe:
        return transcribe_standard_input(command_line.options);
    case Request::help:
        return print(usage_text());
    case Request::version:
        return print(version_text());
    }
    std::unreachable();
}

} // namespace

int main(int argc, char **argv) {
    const std::expected<CommandLine, UsageError> command_line =
        parse_command_line(arguments_of(argc, argv));
    return static_cast<int>(command_line ? answer(*command_line) : end_with(command_line.error()));
}
