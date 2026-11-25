#ifndef MKATOMS_TESTS_PRINTING_HPP
#define MKATOMS_TESTS_PRINTING_HPP

#include "mkatoms/assignment.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/refusal.hpp"

#include <catch2/catch_tostring.hpp>

#include <compare>
#include <expected>
#include <string>

CATCH_REGISTER_ENUM(mkatoms::EntryKind, mkatoms::EntryKind::positive_atom,
                    mkatoms::EntryKind::negated_atom, mkatoms::EntryKind::shown_term)
CATCH_REGISTER_ENUM(mkatoms::Separator, mkatoms::Separator::space, mkatoms::Separator::comma_space)

namespace Catch {

// Prints a refusal kind as its description.
template <> struct StringMaker<mkatoms::RefusalKind> {
    static std::string convert(mkatoms::RefusalKind kind) {
        return std::string{mkatoms::describe(kind)};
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

// Prints a cost as its weights, highest priority first.
template <> struct StringMaker<mkatoms::Cost> {
    static std::string convert(const mkatoms::Cost &cost) {
        return Detail::stringify(cost.weights());
    }
};

// Prints an ordering as its outcome.
template <> struct StringMaker<std::partial_ordering> {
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
