#include "term_scanner.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>

namespace mkatoms {

namespace {

// The spellings of the infimum and the supremum.
constexpr std::string_view infimum = "#inf";
constexpr std::string_view supremum = "#sup";

// Whether c is a lowercase ASCII letter.
constexpr bool is_lowercase(char c) noexcept { return c >= 'a' && c <= 'z'; }

// Whether c is an uppercase ASCII letter.
constexpr bool is_uppercase(char c) noexcept { return c >= 'A' && c <= 'Z'; }

// Whether c is a decimal digit.
constexpr bool is_digit(char c) noexcept { return c >= '0' && c <= '9'; }

// Whether c is an underscore.
constexpr bool is_underscore(char c) noexcept { return c == '_'; }

// Returns the length of the minus sign that text begins with: one, or zero without one.
constexpr std::size_t sign_length(std::string_view text) noexcept {
    return text.starts_with('-') ? 1 : 0;
}

// Whether c may continue a symbol.
constexpr bool continues_symbol(char c) noexcept {
    return is_lowercase(c) || is_uppercase(c) || is_digit(c) || is_underscore(c) || c == '\'';
}

// Returns the length of the longest prefix of text whose characters all qualify.
std::size_t prefix_length(std::string_view text, std::predicate<char> auto qualifies) {
    return static_cast<std::size_t>(
        std::ranges::distance(text.begin(), std::ranges::find_if_not(text, qualifies)));
}

// Returns the length of the symbol that text begins with, if it begins with one.
std::optional<std::size_t> symbol_length(std::string_view text) {
    if (!begins_with_symbol(text)) {
        return std::nullopt;
    }
    return prefix_length(text, continues_symbol);
}

// Returns the length of the string that text begins with, if the string is closed.
std::optional<std::size_t> string_length(std::string_view text) {
    constexpr std::string_view quote_or_escape = R"("\)";
    constexpr std::size_t escape_length = 2;
    for (std::size_t position = text.find_first_of(quote_or_escape, 1);
         position != std::string_view::npos;
         position = text.find_first_of(quote_or_escape, position + escape_length)) {
        if (text.at(position) == '"') {
            return position + 1;
        }
    }
    return std::nullopt;
}

// Returns the length of the infimum or supremum that text begins with, if it begins with one.
std::optional<std::size_t> infinity_length(std::string_view text) {
    if (text.starts_with(infimum)) {
        return infimum.size();
    }
    if (text.starts_with(supremum)) {
        return supremum.size();
    }
    return std::nullopt;
}

} // namespace

bool begins_with_symbol(std::string_view text) {
    const auto *const first_letter = std::ranges::find_if_not(text, is_underscore);
    return first_letter != text.end() && is_lowercase(*first_letter);
}

std::optional<std::size_t> integer_length(std::string_view text) {
    const std::size_t sign = sign_length(text);
    const std::size_t digits = prefix_length(text | std::views::drop(sign), is_digit);
    if (digits == 0) {
        return std::nullopt;
    }
    return sign + digits;
}

std::optional<std::size_t> TermScanner::term_length(std::string_view text) {
    open_groups_.clear();
    const auto complete = [this](State state) {
        return state == State::after_term && open_groups_.empty();
    };
    State state = State::before_term;
    std::size_t length = 0;
    while (!complete(state)) {
        const std::optional<Step> step = advance(state, text | std::views::drop(length));
        if (!step) {
            return std::nullopt;
        }
        state = step->next;
        length += step->length;
    }
    return length;
}

std::optional<TermScanner::Step> TermScanner::advance(State state, std::string_view rest) {
    switch (state) {
    case State::before_term:
        return begin_term(rest);
    case State::before_term_or_close:
        return rest.starts_with(')') ? close() : begin_term(rest);
    case State::after_symbol:
        return rest.starts_with('(') ? open(Group::arguments)
                                     : Step{.next = State::after_term, .length = 0};
    case State::after_term:
        return continue_group(rest);
    }
    std::unreachable();
}

std::optional<TermScanner::Step> TermScanner::begin_term(std::string_view rest) {
    const auto whole_term = [](std::optional<std::size_t> length) {
        return length.transform(
            [](std::size_t read) { return Step{.next = State::after_term, .length = read}; });
    };
    if (rest.starts_with('(')) {
        return open(Group::tuple);
    }
    if (rest.starts_with('"')) {
        return whole_term(string_length(rest));
    }
    if (rest.starts_with('#')) {
        return whole_term(infinity_length(rest));
    }
    const std::size_t sign = sign_length(rest);
    if (const auto length = symbol_length(rest | std::views::drop(sign))) {
        return Step{.next = State::after_symbol, .length = sign + *length};
    }
    return whole_term(integer_length(rest));
}

std::optional<TermScanner::Step> TermScanner::continue_group(std::string_view rest) {
    if (rest.starts_with(')')) {
        return close();
    }
    if (rest.starts_with(',')) {
        const State next =
            open_groups_.back() == Group::tuple ? State::before_term_or_close : State::before_term;
        return Step{.next = next, .length = 1};
    }
    return std::nullopt;
}

TermScanner::Step TermScanner::open(Group group) {
    open_groups_.push_back(group);
    return Step{.next = State::before_term_or_close, .length = 1};
}

TermScanner::Step TermScanner::close() noexcept {
    open_groups_.pop_back();
    return Step{.next = State::after_term, .length = 1};
}

} // namespace mkatoms
