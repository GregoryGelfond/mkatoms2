#include "command_line.hpp"

#include "classify/solver_table.hpp"
#include "escaped.hpp"
#include "mkatoms/assembler.hpp"
#include "mkatoms/lifetime.hpp"
#include "mkatoms/solver.hpp"
#include "mkatoms/view.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <format>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace {

// Sets in a command line what a flag asks for.
using Setting = void (*)(CommandLine &command_line) noexcept;

// A command-line option that takes no value: its short and long names, and its setting.
struct Flag {
    char short_name;
    std::string_view long_name;
    Setting set;
};

// Selects the facts form of the view.
void select_facts(CommandLine &command_line) noexcept {
    command_line.options.view.form = mkatoms::Form::facts;
}

// Selects the meta-model.
void select_meta_model(CommandLine &command_line) noexcept {
    command_line.options.view.wrapping = mkatoms::Wrapping::meta_model;
}

// Omits the marker.
void omit_marker(CommandLine &command_line) noexcept {
    command_line.options.view.marker = mkatoms::Marker::omitted;
}

// Selects every reported answer set.
void select_every_reported(CommandLine &command_line) noexcept {
    command_line.options.selection = mkatoms::Selection::every_reported;
}

// Asks for help, which outranks every other request.
void ask_for_help(CommandLine &command_line) noexcept { command_line.request = Request::help; }

// Asks for the version, unless help, which outranks it, was asked for.
void ask_for_version(CommandLine &command_line) noexcept {
    if (command_line.request != Request::help) {
        command_line.request = Request::version;
    }
}

// The flags, each with its names and its setting.
constexpr std::array flags{
    Flag{.short_name = 'a', .long_name = "facts", .set = select_facts},
    Flag{.short_name = 'm', .long_name = "meta-model", .set = select_meta_model},
    Flag{.short_name = 'n', .long_name = "no-marker", .set = omit_marker},
    Flag{.short_name = 'x', .long_name = "all-answer-sets", .set = select_every_reported},
    Flag{.short_name = 'h', .long_name = "help", .set = ask_for_help},
    Flag{.short_name = 'V', .long_name = "version", .set = ask_for_version},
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

// Returns the flag whose short or long name, as names selects, is name, if one has it.
template <typename Name> std::optional<Flag> flag_named(Name name, Name Flag::*names) noexcept {
    const auto found = std::ranges::find(flags, name, names);
    if (found == flags.end()) {
        return std::nullopt;
    }
    return *found;
}

// Returns a text quoted and escaped, as a usage error quotes an argument.
std::string quoted(std::string_view text) { return "'" + escaped(text) + "'"; }

// Reads the arguments of a command line, one at a time, into the command line they give.
class CommandLineParser {
  public:
    // Reads arguments, which omit the program's name.
    explicit CommandLineParser(
        std::span<const std::string_view> arguments MKATOMS_LIFETIME_BOUND) noexcept
        : unread_{arguments} {}

    // Returns help if asked for, else the first usage error, if any, or else the command line.
    std::expected<CommandLine, UsageError> parse() {
        while (const std::optional<std::string_view> argument = take_argument()) {
            read(*argument);
        }
        if (command_line_.request == Request::help || !first_error_) {
            return command_line_;
        }
        return std::unexpected(std::move(*first_error_));
    }

  private:
    // Returns the next argument, taking it, if one is left.
    std::optional<std::string_view> take_argument() noexcept {
        if (unread_.empty()) {
            return std::nullopt;
        }
        const std::string_view argument = unread_.front();
        unread_ = unread_.subspan(1);
        return argument;
    }

    // Reads an argument: the end of the options, a long option, short options or a positional one.
    void read(std::string_view argument) {
        if (argument == end_of_options) {
            read_positional_arguments();
        } else if (argument.starts_with(long_option_prefix)) {
            read_long_option(argument);
        } else if (argument.starts_with(short_option_prefix) &&
                   argument.size() > short_option_prefix.size()) {
            read_short_options(argument | std::views::drop(short_option_prefix.size()));
        } else {
            reject_positional_argument(argument);
        }
    }

    // Reads every argument left as a positional argument.
    void read_positional_arguments() {
        while (const std::optional<std::string_view> argument = take_argument()) {
            reject_positional_argument(*argument);
        }
    }

    // Reads a long option, as in --facts, --solver=wasp or --solver wasp.
    void read_long_option(std::string_view argument) {
        const auto [name, value] = long_option_of(argument);
        const std::string option = std::string{long_option_prefix} + std::string{name};
        if (name == solver_long_name) {
            name_solver(option, value ? value : take_argument());
            return;
        }
        const std::optional<Flag> flag = flag_named(name, &Flag::long_name);
        if (!flag) {
            keep_usage_error("unknown option " + quoted(argument));
        } else if (value) {
            keep_usage_error("option " + quoted(option) + " takes no value");
        } else {
            flag->set(command_line_);
        }
    }

    // Reads clustered short options: flags, as in -am, then perhaps -s and its value, as in -swasp.
    void read_short_options(std::string_view cluster) {
        const std::string_view::const_iterator solver_option =
            std::ranges::find(cluster, solver_short_name);
        std::ranges::for_each(std::string_view{cluster.begin(), solver_option},
                              [this](char name) { read_short_flag(name); });
        if (solver_option == cluster.end()) {
            return;
        }
        const std::string_view rest{std::next(solver_option), cluster.end()};
        name_solver(std::string{short_option_prefix} + solver_short_name,
                    rest.empty() ? take_argument() : rest);
    }

    // Reads the flag with a short name.
    void read_short_flag(char name) {
        const std::optional<Flag> flag = flag_named(name, &Flag::short_name);
        if (!flag) {
            keep_usage_error("unknown option " + quoted(std::string{short_option_prefix} + name));
            return;
        }
        flag->set(command_line_);
    }

    // Names the solver that an option's value names; a missing or unknown name is a usage error.
    void name_solver(std::string_view option, std::optional<std::string_view> value) {
        if (!value) {
            keep_usage_error("option " + quoted(option) + " requires a solver name");
            return;
        }
        const std::optional<mkatoms::Solver> solver = mkatoms::solver_named(*value);
        if (!solver) {
            keep_usage_error("unknown solver " + quoted(*value));
            return;
        }
        command_line_.options.solver = solver;
    }

    // Rejects a positional argument as a usage error.
    void reject_positional_argument(std::string_view argument) {
        keep_usage_error("unexpected argument " + quoted(argument));
    }

    // Keeps a usage error, unless an earlier one is kept.
    void keep_usage_error(std::string message) {
        if (!first_error_) {
            first_error_ = UsageError{std::move(message)};
        }
    }

    std::span<const std::string_view> unread_;
    CommandLine command_line_;
    std::optional<UsageError> first_error_;
};

} // namespace

std::expected<CommandLine, UsageError>
parse_command_line(std::span<const std::string_view> arguments) {
    return CommandLineParser{arguments}.parse();
}

std::string usage_text() {
    const std::string solver_names =
        mkatoms::solver_table() | std::views::transform(&mkatoms::SolverRow::name) |
        std::views::join_with(std::string_view{" | "}) | std::ranges::to<std::string>();
    return std::format(R"(mkatoms [OPTION]... < SOLVER-OUTPUT

  -a, --facts              write each atom as a fact; marker %%endmodel
  -m, --meta-model         write entries as holds_in(E,K), K numbering the answer sets
  -n, --no-marker          omit the end-of-answer-set marker
  -x, --all-answer-sets    keep every reported answer set; ignore optimisation
  -s, --solver=NAME        {}   (default: recognise)
  -h, --help               print usage and exit
  -V, --version            print the version and exit
)",
                       solver_names);
}

std::string_view version_text() noexcept { return "mkatoms " MKATOMS_VERSION "\n"; }
