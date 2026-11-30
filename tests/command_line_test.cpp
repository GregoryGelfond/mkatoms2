#include "command_line.hpp"

#include "assembler.hpp"
#include "classify/solvers.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "transcribe.hpp"
#include "view.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using mkatoms::Form;
using mkatoms::Marker;
using mkatoms::Options;
using mkatoms::Selection;
using mkatoms::Solver;
using mkatoms::Wrapping;

// The arguments of a command line, without the program's name.
using Arguments = std::vector<std::string_view>;

// Returns what a command line of arguments parses to.
std::expected<CommandLine, UsageError> parsed(const Arguments &arguments) {
    return parse_command_line(arguments);
}

// Returns the request that a command line of arguments makes, or its usage error.
std::expected<Request, UsageError> request_of(const Arguments &arguments) {
    return parsed(arguments).transform(
        [](const CommandLine &command_line) { return command_line.request; });
}

// Returns the command line that transcribes under options.
std::expected<CommandLine, UsageError> transcribing(const Options &options) {
    return CommandLine{.request = Request::transcribe, .options = options};
}

// Returns the usage error with a message.
std::expected<CommandLine, UsageError> misused(std::string message) {
    return std::unexpected(UsageError{std::move(message)});
}

} // namespace

TEST_CASE("no arguments transcribe with the defaults") { CHECK(parsed({}) == transcribing({})); }

TEST_CASE("the options -a and --facts select facts") {
    const std::string_view option = GENERATE("-a", "--facts");
    CAPTURE(option);
    CHECK(parsed({option}) == transcribing({.view = {.form = Form::facts}}));
}

TEST_CASE("the options -m and --meta-model select the meta-model") {
    const std::string_view option = GENERATE("-m", "--meta-model");
    CAPTURE(option);
    CHECK(parsed({option}) == transcribing({.view = {.wrapping = Wrapping::meta_model}}));
}

TEST_CASE("the options -n and --no-marker omit the marker") {
    const std::string_view option = GENERATE("-n", "--no-marker");
    CAPTURE(option);
    CHECK(parsed({option}) == transcribing({.view = {.marker = Marker::omitted}}));
}

TEST_CASE("the options -x and --all-answer-sets keep every reported answer set") {
    const std::string_view option = GENERATE("-x", "--all-answer-sets");
    CAPTURE(option);
    CHECK(parsed({option}) == transcribing({.selection = Selection::every_reported}));
}

TEST_CASE("short options cluster") {
    CHECK(parsed({"-amx"}) ==
          transcribing({.selection = Selection::every_reported,
                        .view = {.form = Form::facts, .wrapping = Wrapping::meta_model}}));
}

TEST_CASE("the arguments --solver=wasp, --solver wasp, -s wasp and -swasp name the solver") {
    const Arguments arguments = GENERATE(values<Arguments>({
        {"--solver=wasp"},
        {"--solver", "wasp"},
        {"-s", "wasp"},
        {"-swasp"},
    }));
    CAPTURE(arguments);
    CHECK(parsed(arguments) == transcribing({.solver = Solver::wasp}));
}

TEST_CASE("a flag may come before s in a cluster") {
    const Arguments arguments = GENERATE(values<Arguments>({{"-as", "wasp"}, {"-aswasp"}}));
    CAPTURE(arguments);
    CHECK(parsed(arguments) ==
          transcribing({.solver = Solver::wasp, .view = {.form = Form::facts}}));
}

TEST_CASE("the argument after --solver or -s is its value, even one that begins with -") {
    const Arguments arguments = GENERATE(values<Arguments>({{"--solver", "-a"}, {"-s", "-a"}}));
    CAPTURE(arguments);
    CHECK(parsed(arguments) == misused("unknown solver '-a'"));
}

TEST_CASE("the last --solver given names the solver") {
    CHECK(parsed({"-s", "clingo", "-s", "wasp"}) == transcribing({.solver = Solver::wasp}));
}

TEST_CASE("an unknown solver name is a usage error naming it") {
    const Arguments arguments =
        GENERATE(values<Arguments>({{"--solver=gringo"}, {"-s", "gringo"}}));
    CAPTURE(arguments);
    CHECK(parsed(arguments) == misused("unknown solver 'gringo'"));
}

TEST_CASE("the option --solver without a value is a usage error") {
    const auto [option, message] = GENERATE(table<std::string_view, std::string>({
        {"--solver", "option '--solver' requires a solver name"},
        {"-s", "option '-s' requires a solver name"},
    }));
    CHECK(parsed({option}) == misused(message));
}

TEST_CASE("an unknown option is a usage error") {
    const std::string_view option = GENERATE("-q", "--quiet");
    CHECK(parsed({option}) == misused("unknown option '" + std::string{option} + "'"));
}

TEST_CASE("an abbreviated long option is a usage error") {
    CHECK(parsed({"--fac"}) == misused("unknown option '--fac'"));
}

TEST_CASE("a value given to an option that takes none is a usage error") {
    CHECK(parsed({"--facts=yes"}) == misused("option '--facts' takes no value"));
}

TEST_CASE("a positional argument is a usage error") {
    const std::string_view argument = GENERATE("transcript.txt", "-");
    CHECK(parsed({argument}) == misused("unexpected argument '" + std::string{argument} + "'"));
}

TEST_CASE("a usage error naming an argument with a control byte escapes it") {
    const auto [argument, message] = GENERATE(table<std::string_view, std::string>({
        {"-\x1b", R"(unknown option '-\x1b')"},
        {"--solver=\x07", R"(unknown solver '\x07')"},
        {"\x1b[2J", R"(unexpected argument '\x1b[2J')"},
    }));
    CHECK(parsed({argument}) == misused(message));
}

TEST_CASE("the argument -- ends the options") {
    CHECK(parsed({"--"}) == transcribing({}));
    CHECK(parsed({"--", "x"}) == misused("unexpected argument 'x'"));
    CHECK(parsed({"--", "-a"}) == misused("unexpected argument '-a'"));
    CHECK(parsed({"--", "--help"}) == misused("unexpected argument '--help'"));
}

TEST_CASE("the first usage error is the one reported") {
    CHECK(parsed({"-q", "transcript.txt"}) == misused("unknown option '-q'"));
    CHECK(parsed({"-qz"}) == misused("unknown option '-q'"));
}

TEST_CASE("the options -h and --help request help, whatever else is given") {
    const Arguments arguments = GENERATE(values<Arguments>({
        {"-h"},
        {"--help"},
        {"-amh"},
        {"--version", "--help"},
        {"--help", "-V"},
        {"-q", "--help"},
        {"-qh"},
        {"--solver=gringo", "-h"},
        {"-h", "transcript.txt"},
    }));
    CAPTURE(arguments);
    CHECK(request_of(arguments) == Request::help);
}

TEST_CASE("the options -V and --version request the version") {
    const Arguments arguments = GENERATE(values<Arguments>({{"-V"}, {"--version"}, {"-xV"}}));
    CAPTURE(arguments);
    CHECK(request_of(arguments) == Request::version);
}

TEST_CASE("a usage error outranks a request for the version") {
    CHECK(parsed({"--version", "-q"}) == misused("unknown option '-q'"));
}

TEST_CASE("the usage shows the synopsis and every option") {
    CHECK(usage_text() ==
          "mkatoms [OPTION]... < SOLVER-OUTPUT\n"
          "\n"
          "  -a, --facts              write each atom as a fact; marker %%endmodel\n"
          "  -m, --meta-model         write entries as holds_in(E,K), K numbering the answer sets\n"
          "  -n, --no-marker          omit the end-of-answer-set marker\n"
          "  -x, --all-answer-sets    keep every reported answer set, not only the optimal ones\n"
          "  -s, --solver=NAME        clingo | clingcon | zetesis | dlv | wasp   (default: "
          "recognise)\n"
          "  -h, --help               print usage and exit\n"
          "  -V, --version            print the version and exit\n");
}

TEST_CASE("the usage names each solver that --solver takes") {
    for (const mkatoms::SolverRow &row : mkatoms::solver_table()) {
        CAPTURE(row.name);
        CHECK(usage_text().contains(std::string{" "} + std::string{row.name} + " "));
    }
}

TEST_CASE("the version text is mkatoms 3.0.0") { CHECK(version_text() == "mkatoms 3.0.0\n"); }
