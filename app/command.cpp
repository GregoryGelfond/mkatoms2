#include "command.hpp"

#include "assembler.hpp"
#include "classify/solvers.hpp"
#include "escaped.hpp"
#include "io.hpp"
#include "refusal.hpp"
#include "transcribe.hpp"
#include "view.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <format>
#include <iterator>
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

// The long name of an option that takes no value, as in facts, and its short name, as in a.
struct LongName {
    std::string_view long_name;
    char short_name;
};

// The long names of the options that take no value.
constexpr std::array long_names{
    LongName{.long_name = "facts", .short_name = 'a'},
    LongName{.long_name = "meta-model", .short_name = 'm'},
    LongName{.long_name = "no-marker", .short_name = 'n'},
    LongName{.long_name = "all-answer-sets", .short_name = 'x'},
    LongName{.long_name = "help", .short_name = 'h'},
    LongName{.long_name = "version", .short_name = 'V'},
};

// The names of the option that names the solver, the one option that takes a value.
constexpr char solver_short_name = 's';
constexpr std::string_view solver_long_name = "solver";

// What begins a short option, as in -a, and a long option, as in --facts.
constexpr std::string_view short_option_prefix = "-";
constexpr std::string_view long_option_prefix = "--";

// The argument that ends the options.
constexpr std::string_view end_of_options = "--";

// What separates a long option's name from its value, as in --solver=wasp.
constexpr char value_separator = '=';

// What begins each diagnostic.
constexpr std::string_view diagnostic_prefix = "mkatoms: ";

// The line that follows the diagnostic of a usage error.
constexpr std::string_view help_hint = "Try 'mkatoms --help'.";

// The whole diagnostic of exhausted memory.
constexpr std::string_view out_of_memory_diagnostic = "mkatoms: out of memory\n";
static_assert(out_of_memory_diagnostic.starts_with(diagnostic_prefix));

// The arguments of a command line that are left to read.
using UnreadArguments = std::span<const std::string_view>;

// A long option as given: its name, as in solver, and its value, if one follows the separator.
struct LongOption {
    std::string_view name;
    std::optional<std::string_view> value;
};

// Returns the long option that an argument beginning with the long option prefix gives.
LongOption long_option_of(std::string_view argument) noexcept {
    const std::string_view option = argument | std::views::drop(long_option_prefix.size());
    const std::size_t separator = option.find(value_separator);
    if (separator == std::string_view::npos) {
        return {.name = option, .value = std::nullopt};
    }
    return {.name = option | std::views::take(separator),
            .value = option | std::views::drop(separator + 1)};
}

// Returns the short name of the option that takes no value with a long name, if one has it.
std::optional<char> short_name_of(std::string_view long_name) noexcept {
    const auto *const found = std::ranges::find(long_names, long_name, &LongName::long_name);
    if (found == long_names.end()) {
        return std::nullopt;
    }
    return found->short_name;
}

// Returns a text quoted and escaped, as a usage error quotes an argument.
std::string quoted(std::string_view text) { return "'" + mkatoms::escaped(text) + "'"; }

// Returns the usage error of a positional argument, which the command takes none of.
UsageError unexpected_argument(std::string_view argument) {
    return UsageError{"unexpected argument " + quoted(argument)};
}

// Returns the earlier of two usage errors, in the order the arguments gave them, if either is one.
std::optional<UsageError> earlier_of(std::optional<UsageError> first,
                                     std::optional<UsageError> second) {
    if (first) {
        return first;
    }
    return second;
}

// Returns the next argument, taking it, if one is left.
std::optional<std::string_view> take_argument(UnreadArguments &unread) noexcept {
    if (unread.empty()) {
        return std::nullopt;
    }
    const std::string_view argument = unread.front();
    unread = unread.subspan(1);
    return argument;
}

// Sets in a command line what the option that takes no value with a short name asks for; a short
// name that no such option has is a usage error.
std::optional<UsageError> read_flag(char short_name, CommandLine &command_line) {
    switch (short_name) {
    case 'a':
        command_line.options.view.form = mkatoms::Form::facts;
        return std::nullopt;
    case 'm':
        command_line.options.view.wrapping = mkatoms::Wrapping::meta_model;
        return std::nullopt;
    case 'n':
        command_line.options.view.marker = mkatoms::Marker::omitted;
        return std::nullopt;
    case 'x':
        command_line.options.selection = mkatoms::Selection::every_reported;
        return std::nullopt;
    case 'h':
        command_line.request = Request::help;
        return std::nullopt;
    case 'V':
        if (command_line.request != Request::help) {
            command_line.request = Request::version;
        }
        return std::nullopt;
    default:
        return UsageError{"unknown option " +
                          quoted(std::string{short_option_prefix} + short_name)};
    }
}

// Names in a command line the solver that an option's value names; a missing or unknown name is a
// usage error.
std::optional<UsageError> name_solver(std::string_view option,
                                      std::optional<std::string_view> value,
                                      CommandLine &command_line) {
    if (!value) {
        return UsageError{"option " + quoted(option) + " requires a solver name"};
    }
    const std::optional<mkatoms::Solver> solver = mkatoms::solver_named(*value);
    if (!solver) {
        return UsageError{"unknown solver " + quoted(*value)};
    }
    command_line.options.solver = solver;
    return std::nullopt;
}

// Reads a long option, as in --facts, --solver=wasp or --solver wasp, whose solver's name, when no
// value follows the separator, is the next argument; returns its usage error, if any.
std::optional<UsageError> read_long_option(std::string_view argument, UnreadArguments &unread,
                                           CommandLine &command_line) {
    const auto [name, value] = long_option_of(argument);
    const std::string option = std::string{long_option_prefix} + std::string{name};
    if (name == solver_long_name) {
        return name_solver(option, value ? value : take_argument(unread), command_line);
    }
    const std::optional<char> short_name = short_name_of(name);
    if (!short_name) {
        return UsageError{"unknown option " + quoted(argument)};
    }
    if (value) {
        return UsageError{"option " + quoted(option) + " takes no value"};
    }
    return read_flag(*short_name, command_line);
}

// Reads clustered short options: flags, as in -am, then perhaps -s and its value, as in -swasp, or
// as the next argument, as in -s wasp; returns their first usage error, if any.
std::optional<UsageError> read_short_options(std::string_view cluster, UnreadArguments &unread,
                                             CommandLine &command_line) {
    const std::string_view::const_iterator solver_option =
        std::ranges::find(cluster, solver_short_name);
    std::optional<UsageError> first_error;
    for (const char short_name : std::string_view{cluster.begin(), solver_option}) {
        first_error = earlier_of(std::move(first_error), read_flag(short_name, command_line));
    }
    if (solver_option != cluster.end()) {
        const std::string option = std::string{short_option_prefix} + solver_short_name;
        const std::string_view rest{std::next(solver_option), cluster.end()};
        const std::optional<std::string_view> value = rest.empty() ? take_argument(unread) : rest;
        first_error = earlier_of(std::move(first_error), name_solver(option, value, command_line));
    }
    return first_error;
}

// Reads every argument left as a positional argument, taking them; returns the usage error of the
// first, if any.
std::optional<UsageError> read_positional_arguments(UnreadArguments &unread) {
    const std::optional<UsageError> first_error =
        take_argument(unread).transform(unexpected_argument);
    unread = {};
    return first_error;
}

// Reads an argument, and the arguments left that it takes: the end of the options, a long option,
// short options or a positional argument; returns their first usage error, if any.
std::optional<UsageError> read_argument(std::string_view argument, UnreadArguments &unread,
                                        CommandLine &command_line) {
    if (argument == end_of_options) {
        return read_positional_arguments(unread);
    }
    if (argument.starts_with(long_option_prefix)) {
        return read_long_option(argument, unread, command_line);
    }
    if (argument.starts_with(short_option_prefix) && argument.size() > short_option_prefix.size()) {
        return read_short_options(argument | std::views::drop(short_option_prefix.size()), unread,
                                  command_line);
    }
    return unexpected_argument(argument);
}

// Returns what an inconclusive run lacks, as its diagnostic names it; none for a conclusive run.
std::optional<std::string_view> missing_from(const mkatoms::Outcome &outcome) noexcept {
    switch (outcome.status) {
    case mkatoms::Status::conclusive:
        return std::nullopt;
    case mkatoms::Status::no_input:
        return "no solver output";
    case mkatoms::Status::no_conclusion:
        return "the solver reached no conclusion";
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
    return refusal.excerpt.empty() ? located : located + ": " + mkatoms::escaped(refusal.excerpt);
}

// Writes a diagnostic to diagnostics, if it can.
void diagnose(std::string_view message, mkatoms::ByteSink &diagnostics) {
    static_cast<void>(
        diagnostics.write(std::string{diagnostic_prefix} + std::string{message} + "\n"));
}

// Diagnoses what an outcome lacks, if anything, and returns the exit status.
ExitStatus end_with(const mkatoms::Outcome &outcome, mkatoms::ByteSink &diagnostics) {
    const std::optional<std::string_view> missing = missing_from(outcome);
    if (!missing) {
        return ExitStatus::success;
    }
    diagnose(*missing, diagnostics);
    return ExitStatus::inconclusive;
}

// Diagnoses a refusal, and returns the exit status.
ExitStatus end_with(const mkatoms::Refusal &refusal, mkatoms::ByteSink &diagnostics) {
    diagnose(refusal_message(refusal), diagnostics);
    return ExitStatus::refused;
}

// Diagnoses an I/O failure, and returns the exit status.
ExitStatus end_with(const mkatoms::IoFailure &failure, mkatoms::ByteSink &diagnostics) {
    diagnose(mkatoms::describe(failure), diagnostics);
    return ExitStatus::resource_failure;
}

// Diagnoses a usage error, pointing to the help, and returns the exit status.
ExitStatus end_with(const UsageError &error, mkatoms::ByteSink &diagnostics) {
    diagnose(error.message + "\n" + std::string{help_hint}, diagnostics);
    return ExitStatus::usage_error;
}

// Writes text to the output, and returns the exit status.
ExitStatus print(std::string_view text, mkatoms::ByteSink &output, mkatoms::ByteSink &diagnostics) {
    const std::expected<void, mkatoms::IoFailure> written = output.write(text);
    return written ? ExitStatus::success : end_with(written.error(), diagnostics);
}

// Transcribes the input to the output under options, and returns the exit status.
ExitStatus transcribe_input(const mkatoms::Options &options, mkatoms::ByteSource &input,
                            mkatoms::ByteSink &output, mkatoms::ByteSink &diagnostics) {
    const std::expected<mkatoms::Outcome, mkatoms::Failure> transcribed =
        mkatoms::transcribe(input, output, options);
    if (!transcribed) {
        return std::visit(
            [&diagnostics](const auto &failure) { return end_with(failure, diagnostics); },
            transcribed.error());
    }
    return end_with(*transcribed, diagnostics);
}

// Answers a command line's request from input to output, and returns the exit status.
ExitStatus answer(const CommandLine &command_line, mkatoms::ByteSource &input,
                  mkatoms::ByteSink &output, mkatoms::ByteSink &diagnostics) {
    switch (command_line.request) {
    case Request::help:
        return print(usage_text(), output, diagnostics);
    case Request::version:
        return print(version_text(), output, diagnostics);
    case Request::transcribe:
        break;
    }
    return transcribe_input(command_line.options, input, output, diagnostics);
}

} // namespace

std::expected<CommandLine, UsageError>
parse_command_line(std::span<const std::string_view> arguments) {
    CommandLine command_line;
    std::optional<UsageError> first_error;
    UnreadArguments unread = arguments;
    while (const std::optional<std::string_view> argument = take_argument(unread)) {
        first_error =
            earlier_of(std::move(first_error), read_argument(*argument, unread, command_line));
    }
    if (command_line.request == Request::help || !first_error) {
        return command_line;
    }
    return std::unexpected(std::move(*first_error));
}

std::string usage_text() {
    const std::string solver_names =
        mkatoms::solver_table() | std::views::transform(&mkatoms::SolverRow::name) |
        std::views::join_with(std::string_view{" | "}) | std::ranges::to<std::string>();
    return std::format(R"(mkatoms [OPTION]... < SOLVER-OUTPUT

  -a, --facts              write each atom as a fact; marker %%endmodel
  -m, --meta-model         write entries as holds_in(E,K), K numbering the answer sets
  -n, --no-marker          omit the end-of-answer-set marker
  -x, --all-answer-sets    keep every reported answer set, not only the optimal ones
  -s, --solver=NAME        {}   (default: recognise)
  -h, --help               print usage and exit
  -V, --version            print the version and exit
)",
                       solver_names);
}

std::string_view version_text() noexcept { return "mkatoms " MKATOMS_VERSION "\n"; }

ExitStatus run_command(std::span<const char *const> arguments, mkatoms::ByteSource &input,
                       mkatoms::ByteSink &output, mkatoms::ByteSink &diagnostics) {
    try {
        const std::vector<std::string_view> command_line_arguments =
            arguments | std::ranges::to<std::vector<std::string_view>>();
        const std::expected<CommandLine, UsageError> command_line =
            parse_command_line(command_line_arguments);
        return command_line ? answer(*command_line, input, output, diagnostics)
                            : end_with(command_line.error(), diagnostics);
    } catch (const std::bad_alloc &) {
        static_cast<void>(diagnostics.write(out_of_memory_diagnostic));
        return ExitStatus::resource_failure;
    }
}
