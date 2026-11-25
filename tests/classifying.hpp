#ifndef MKATOMS_TESTS_CLASSIFYING_HPP
#define MKATOMS_TESTS_CLASSIFYING_HPP

#include "classify/classification.hpp"
#include "transcribing.hpp"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <initializer_list>
#include <ios>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using mkatoms::Classification;

// Returns the lines of a recorded transcript, such as clingo/enumeration, without terminators.
inline std::vector<std::string> transcript_lines(std::string_view recorded_case) {
    std::ifstream transcript{recorded_file_path(recorded_case, "output.txt"), std::ios::binary};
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
std::vector<Classification> classify_lines(Lines &classifier, const LineRange &lines) {
    std::vector<Classification> results;
    for (const std::string_view line : lines) {
        results.push_back(classifier.classify(line));
        if (!results.back()) {
            break;
        }
    }
    return results;
}

#endif // MKATOMS_TESTS_CLASSIFYING_HPP
