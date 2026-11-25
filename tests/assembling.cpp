#include "assembling.hpp"

#include "mkatoms/answer_set.hpp"
#include "mkatoms/assembler.hpp"
#include "mkatoms/assignment.hpp"
#include "mkatoms/cost.hpp"
#include "mkatoms/entry.hpp"
#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <catch2/catch_test_macros.hpp>

#include <expected>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>

Events ev(mkatoms::Event event) { return Events{std::move(event)}; }

mkatoms::Event cost_reported(std::expected<mkatoms::Cost, mkatoms::LineRefusalKind> cost) {
    REQUIRE(cost.has_value());
    return mkatoms::event::CostReported{*std::move(cost)};
}

Events answer(std::string_view entries) {
    return Events{mkatoms::event::AnswerBegins{},
                  mkatoms::event::Entries{.line = entries, .separator = mkatoms::Separator::space}};
}

Events answer(std::string_view entries, std::string_view weights) {
    Events events = answer(entries);
    events.push_back(cost_reported(mkatoms::Cost::positional(weights)));
    return events;
}

Events settled(std::string_view entries, std::string_view weights) {
    return Events{mkatoms::event::SettledAnswersFollow{},
                  mkatoms::event::Entries{.line = entries, .separator = mkatoms::Separator::space},
                  cost_reported(mkatoms::Cost::positional(weights))};
}

Events brace(std::string_view entries) {
    return Events{
        mkatoms::event::Entries{.line = entries, .separator = mkatoms::Separator::comma_space}};
}

Events brace(std::string_view entries, std::string_view pairs) {
    Events events = brace(entries);
    events.push_back(cost_reported(mkatoms::Cost::levelled(pairs)));
    return events;
}

std::string entry_text(const mkatoms::AnswerSet &answer_set) {
    return answer_set.entries() |
           std::views::transform([](const mkatoms::Entry &entry) { return entry.text; }) |
           std::views::join_with(' ') | std::ranges::to<std::string>();
}

std::string assignment_text(const mkatoms::AnswerSet &answer_set) {
    return answer_set.assignments() |
           std::views::transform([](const mkatoms::Assignment &assignment) {
               return std::string{assignment.variable} + "=" + std::string{assignment.value};
           }) |
           std::views::join_with(' ') | std::ranges::to<std::string>();
}

std::unexpected<mkatoms::AssemblyFailure> refused(mkatoms::LineRefusalKind kind) {
    return std::unexpected<mkatoms::AssemblyFailure>{kind};
}

std::expected<void, mkatoms::AssemblyFailure>
RecordingSink::accept(const mkatoms::AnswerSet &answer_set) {
    texts_.push_back(entry_text(answer_set));
    assignment_texts_.push_back(assignment_text(answer_set));
    return {};
}

const Texts &RecordingSink::texts() const noexcept { return texts_; }

const Texts &RecordingSink::assignment_texts() const noexcept { return assignment_texts_; }
