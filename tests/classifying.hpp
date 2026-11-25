#ifndef MKATOMS_TESTS_CLASSIFYING_HPP
#define MKATOMS_TESTS_CLASSIFYING_HPP

#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>
#include <initializer_list>
#include <ranges>
#include <string_view>
#include <vector>

// The result of classifying a line: its event, or its refusal.
using Classified = std::expected<mkatoms::Event, mkatoms::RefusalKind>;

// Classifies lines in order with a classifier, giving each result up to the first refusal.
template <typename Lines,
          std::ranges::input_range LineRange = std::initializer_list<std::string_view>>
std::vector<Classified> classify_lines(Lines &classifier, const LineRange &lines) {
    std::vector<Classified> results;
    for (const std::string_view line : lines) {
        results.push_back(classifier.classify(line));
        if (!results.back()) {
            break;
        }
    }
    return results;
}

#endif // MKATOMS_TESTS_CLASSIFYING_HPP
