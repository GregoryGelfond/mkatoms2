#ifndef MKATOMS_TESTS_PRINTING_HPP
#define MKATOMS_TESTS_PRINTING_HPP

#include "assembler.hpp"
#include "assignment.hpp"
#include "classify/solvers.hpp"
#include "command.hpp"
#include "command_line.hpp"
#include "entry.hpp"
#include "event.hpp"
#include "io.hpp"
#include "refusal.hpp"
#include "transcribe.hpp"
#include "view.hpp"

#include <catch2/catch_tostring.hpp>

#include <compare>
#include <expected>
#include <string>
#include <variant>

CATCH_REGISTER_ENUM(mkatoms::EntryKind, mkatoms::EntryKind::positive_atom,
                    mkatoms::EntryKind::negated_atom, mkatoms::EntryKind::shown_term)
CATCH_REGISTER_ENUM(mkatoms::Separator, mkatoms::Separator::space, mkatoms::Separator::comma_space)
CATCH_REGISTER_ENUM(mkatoms::Cue, mkatoms::Cue::skipped, mkatoms::Cue::answer_begins,
                    mkatoms::Cue::settled_answers_follow, mkatoms::Cue::assignments_follow,
                    mkatoms::Cue::optimum_proven, mkatoms::Cue::satisfiable,
                    mkatoms::Cue::unsatisfiable, mkatoms::Cue::unknown,
                    mkatoms::Cue::search_exhausted, mkatoms::Cue::search_cut_short,
                    mkatoms::Cue::optimisation_reported, mkatoms::Cue::costs_not_optimised)
CATCH_REGISTER_ENUM(mkatoms::Selection, mkatoms::Selection::optimal,
                    mkatoms::Selection::every_reported)
CATCH_REGISTER_ENUM(mkatoms::Status, mkatoms::Status::conclusive, mkatoms::Status::no_input,
                    mkatoms::Status::no_conclusion, mkatoms::Status::unknown,
                    mkatoms::Status::truncated, mkatoms::Status::cut_short,
                    mkatoms::Status::optimality_unproven)
CATCH_REGISTER_ENUM(mkatoms::Form, mkatoms::Form::plain, mkatoms::Form::facts)
CATCH_REGISTER_ENUM(mkatoms::Wrapping, mkatoms::Wrapping::none, mkatoms::Wrapping::meta_model)
CATCH_REGISTER_ENUM(mkatoms::Marker, mkatoms::Marker::written, mkatoms::Marker::omitted)
CATCH_REGISTER_ENUM(Request, Request::transcribe, Request::help, Request::version)
CATCH_REGISTER_ENUM(ExitStatus, ExitStatus::success, ExitStatus::inconclusive,
                    ExitStatus::usage_error, ExitStatus::refused, ExitStatus::resource_failure)

namespace Catch {

// Prints a solver as its name on the command line.
template <> struct StringMaker<mkatoms::Solver> {
    static std::string convert(mkatoms::Solver solver) {
        return std::string{mkatoms::row_of(solver).name};
    }
};

// Prints a refusal kind as its description.
template <> struct StringMaker<mkatoms::RefusalKind> {
    static std::string convert(const mkatoms::RefusalKind &kind) {
        return std::string{mkatoms::describe(kind)};
    }
};

// Prints a line refusal kind as its description.
template <> struct StringMaker<mkatoms::LineRefusalKind> {
    static std::string convert(mkatoms::LineRefusalKind kind) {
        return std::string{mkatoms::describe(kind)};
    }
};

// Prints an I/O failure as what failed.
template <> struct StringMaker<mkatoms::IoFailure> {
    static std::string convert(const mkatoms::IoFailure &failure) {
        return "I/O failure: " + mkatoms::describe(failure);
    }
};

// Prints the refusal of a term as the term.
template <> struct StringMaker<mkatoms::TermRefusal> {
    static std::string convert(const mkatoms::TermRefusal &refusal) {
        return "refused term " + Detail::stringify(refusal.term);
    }
};

// Prints an assembly failure as the refusal or the I/O failure it holds.
template <> struct StringMaker<mkatoms::AssemblyFailure> {
    static std::string convert(const mkatoms::AssemblyFailure &failure) {
        return std::visit([](const auto &held) { return Detail::stringify(held); }, failure);
    }
};

// Prints a refusal as its line, the description of its kind, and its excerpt.
template <> struct StringMaker<mkatoms::Refusal> {
    static std::string convert(const mkatoms::Refusal &refusal) {
        return "line " + Detail::stringify(refusal.line) + ": " + Detail::stringify(refusal.kind) +
               ": " + Detail::stringify(refusal.excerpt);
    }
};

// Prints a failure of transcription as the refusal or the I/O failure it holds.
template <> struct StringMaker<mkatoms::Failure> {
    static std::string convert(const mkatoms::Failure &failure) {
        return std::visit([](const auto &held) { return Detail::stringify(held); }, failure);
    }
};

// Prints an outcome as its status and the number of answer sets emitted.
template <> struct StringMaker<mkatoms::Outcome> {
    static std::string convert(const mkatoms::Outcome &outcome) {
        return "{" + Detail::stringify(outcome.status) + ", " + Detail::stringify(outcome.emitted) +
               " emitted}";
    }
};

// Prints view options as their form, wrapping and marker.
template <> struct StringMaker<mkatoms::ViewOptions> {
    static std::string convert(const mkatoms::ViewOptions &view) {
        return "{" + Detail::stringify(view.form) + ", " + Detail::stringify(view.wrapping) + ", " +
               Detail::stringify(view.marker) + "}";
    }
};

// Prints options as the solver they name, if any, their selection and their view options.
template <> struct StringMaker<mkatoms::Options> {
    static std::string convert(const mkatoms::Options &options) {
        const std::string solver =
            options.solver ? Detail::stringify(*options.solver) : std::string{"no solver"};
        return "{" + solver + ", " + Detail::stringify(options.selection) + ", " +
               Detail::stringify(options.view) + "}";
    }
};

// Prints a command line as its request and its options.
template <> struct StringMaker<CommandLine> {
    static std::string convert(const CommandLine &command_line) {
        return "{" + Detail::stringify(command_line.request) + ", " +
               Detail::stringify(command_line.options) + "}";
    }
};

// Prints a usage error as its message.
template <> struct StringMaker<UsageError> {
    static std::string convert(const UsageError &error) {
        return "usage error " + Detail::stringify(error.message);
    }
};

// Prints an entry as its text and kind.
template <> struct StringMaker<mkatoms::Entry> {
    static std::string convert(const mkatoms::Entry &entry) {
        return "{" + Detail::stringify(entry.text) + ", " + Detail::stringify(entry.kind) + "}";
    }
};

// Prints an assignment as its variable and value.
template <> struct StringMaker<mkatoms::Assignment> {
    static std::string convert(const mkatoms::Assignment &assignment) {
        return Detail::stringify(assignment.variable) + "=" + Detail::stringify(assignment.value);
    }
};

// Prints an event as its cue, or as its kind with the line it carries.
template <> struct StringMaker<mkatoms::Event> {
    // Prints each kind of event.
    struct Printer {
        std::string operator()(mkatoms::Cue cue) const { return Detail::stringify(cue); }
        std::string operator()(const mkatoms::event::Entries &entries) const {
            return "Entries{" + Detail::stringify(entries.line) + ", " +
                   Detail::stringify(entries.separator) + "}";
        }
        std::string operator()(const mkatoms::event::Assignments &assignments) const {
            return "Assignments{" + Detail::stringify(assignments.line) + "}";
        }
        std::string operator()(const mkatoms::event::CostReported & /*event*/) const {
            return "CostReported";
        }
    };

    static std::string convert(const mkatoms::Event &event) { return std::visit(Printer{}, event); }
};

// Prints an ordering as its outcome.
template <> struct StringMaker<std::partial_ordering> {
    // NOLINTNEXTLINE(modernize-use-string-view): Catch2 has each convert return a std::string
    static std::string convert(std::partial_ordering ordering) {
        if (std::is_lt(ordering)) {
            return "less";
        }
        if (std::is_gt(ordering)) {
            return "greater";
        }
        return std::is_eq(ordering) ? "equivalent" : "unordered";
    }
};

// Prints a result as its value or its error.
template <typename Value, typename Error> struct StringMaker<std::expected<Value, Error>> {
    static std::string convert(const std::expected<Value, Error> &result) {
        return result ? Detail::stringify(*result)
                      : "unexpected " + Detail::stringify(result.error());
    }
};

// Prints a result without a value as its success or its error.
template <typename Error> struct StringMaker<std::expected<void, Error>> {
    static std::string convert(const std::expected<void, Error> &result) {
        return result ? "success" : "unexpected " + Detail::stringify(result.error());
    }
};

// Prints an error as the error it holds.
template <typename Error> struct StringMaker<std::unexpected<Error>> {
    static std::string convert(const std::unexpected<Error> &failure) {
        return "unexpected " + Detail::stringify(failure.error());
    }
};

} // namespace Catch

#endif // MKATOMS_TESTS_PRINTING_HPP
