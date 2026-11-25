#include "command.hpp"

#include "command_line.hpp"
#include "escaped.hpp"
#include "mkatoms/assembler.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/lifetime.hpp"
#include "mkatoms/refusal.hpp"
#include "mkatoms/transcribe.hpp"

#include <expected>
#include <new>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

// What begins each diagnostic.
constexpr std::string_view diagnostic_prefix = "mkatoms: ";

// The line that follows the diagnostic of a usage error.
constexpr std::string_view help_hint = "Try 'mkatoms --help'.";

// The whole diagnostic of exhausted memory, which is written without allocating.
constexpr std::string_view out_of_memory_diagnostic = "mkatoms: out of memory\n";
static_assert(out_of_memory_diagnostic.starts_with(diagnostic_prefix));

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

// The command, answering a command line from its input to its output, with its diagnostics.
class Command {
  public:
    // Answers from input to output, writing diagnostics to diagnostics.
    Command(mkatoms::ByteSource &input MKATOMS_LIFETIME_BOUND,
            mkatoms::ByteSink &output MKATOMS_LIFETIME_BOUND,
            mkatoms::ByteSink &diagnostics MKATOMS_LIFETIME_BOUND) noexcept
        : input_{&input}, output_{&output}, diagnostics_{&diagnostics} {}

    // Answers the request of the arguments after the program's name, and returns the exit status.
    ExitStatus run(std::span<const char *const> arguments) {
        const std::vector<std::string_view> command_line_arguments =
            arguments | std::ranges::to<std::vector<std::string_view>>();
        const std::expected<CommandLine, UsageError> command_line =
            parse_command_line(command_line_arguments);
        return command_line ? answer(*command_line) : end_with(command_line.error());
    }

  private:
    // Answers a command line's request, and returns the exit status.
    ExitStatus answer(const CommandLine &command_line) {
        switch (command_line.request) {
        case Request::transcribe:
            return transcribe_input(command_line.options);
        case Request::help:
            return print(usage_text());
        case Request::version:
            return print(version_text());
        }
        std::unreachable();
    }

    // Transcribes the input to the output, and returns the exit status.
    ExitStatus transcribe_input(const mkatoms::Options &options) {
        const std::expected<mkatoms::Report, mkatoms::Failure> transcribed =
            mkatoms::transcribe(*input_, *output_, options);
        if (!transcribed) {
            return std::visit([this](const auto &failure) { return end_with(failure); },
                              transcribed.error());
        }
        return end_with(*transcribed);
    }

    // Writes text to the output, and returns the exit status.
    ExitStatus print(std::string_view text) {
        const std::expected<void, mkatoms::IoFailure> written = output_->write(text);
        return written ? ExitStatus::success : end_with(written.error());
    }

    // Diagnoses what a report lacks, if anything, and returns the exit status.
    ExitStatus end_with(const mkatoms::Report &report) {
        const std::optional<std::string_view> missing = missing_from(report);
        if (!missing) {
            return ExitStatus::success;
        }
        diagnose(*missing);
        return ExitStatus::inconclusive;
    }

    // Diagnoses a refusal, and returns the exit status.
    ExitStatus end_with(const mkatoms::Refusal &refusal) {
        diagnose(refusal_message(refusal));
        return ExitStatus::refused;
    }

    // Diagnoses an I/O failure, and returns the exit status.
    ExitStatus end_with(const mkatoms::IoFailure &failure) {
        diagnose(failure.what);
        return ExitStatus::resource_failure;
    }

    // Diagnoses a usage error, pointing to the help, and returns the exit status.
    ExitStatus end_with(const UsageError &error) {
        diagnose(error.message + "\n" + std::string{help_hint});
        return ExitStatus::usage_error;
    }

    // Writes a diagnostic, if it can.
    void diagnose(std::string_view message) {
        static_cast<void>(
            diagnostics_->write(std::string{diagnostic_prefix} + std::string{message} + "\n"));
    }

    mkatoms::ByteSource *input_;     // never null
    mkatoms::ByteSink *output_;      // never null
    mkatoms::ByteSink *diagnostics_; // never null
};

} // namespace

ExitStatus run_command(std::span<const char *const> arguments, mkatoms::ByteSource &input,
                       mkatoms::ByteSink &output, mkatoms::ByteSink &diagnostics) {
    try {
        return Command{input, output, diagnostics}.run(arguments);
    } catch (const std::bad_alloc &) {
        static_cast<void>(diagnostics.write(out_of_memory_diagnostic));
        return ExitStatus::resource_failure;
    }
}
