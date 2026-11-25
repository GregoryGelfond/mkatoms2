#ifndef MKATOMS_TESTS_CLASSIFYING_HPP
#define MKATOMS_TESTS_CLASSIFYING_HPP

#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <catch2/catch_test_macros.hpp>

#include <expected>
#include <fstream>
#include <initializer_list>
#include <ios>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The result of classifying a line: its event, or its refusal.
using Classified = std::expected<mkatoms::Event, mkatoms::RefusalKind>;

// Returns the lines of a recorded transcript, such as clingo/enumeration, without terminators.
inline std::vector<std::string> transcript_lines(std::string_view recorded_case) {
    std::ifstream transcript{std::string{MKATOMS_TRANSCRIPTS_DIR} + "/" +
                                 std::string{recorded_case} + "/output.txt",
                             std::ios::binary};
    REQUIRE(transcript.is_open());
    std::vector<std::string> lines;
    for (std::string line; std::getline(transcript, line);) {
        if (line.ends_with('\r')) {
            line.pop_back();
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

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
