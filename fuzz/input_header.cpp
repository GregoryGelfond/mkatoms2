#include "input_header.hpp"

#include "mkatoms/assembler.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/solver.hpp"
#include "mkatoms/transcribe.hpp"
#include "mkatoms/view.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace {

using mkatoms::Form;
using mkatoms::Marker;
using mkatoms::Selection;
using mkatoms::Solver;
using mkatoms::Wrapping;

// The solvers that an options byte names by their number; any other number selects recognition.
constexpr std::array named_solvers{Solver::clingo, Solver::clingcon, Solver::zetesis, Solver::dlv,
                                   Solver::wasp};

// The bits of an options byte that select the selection, the form, the wrapping and the marker.
constexpr unsigned selection_bit = 0;
constexpr unsigned form_bit = 1;
constexpr unsigned wrapping_bit = 2;
constexpr unsigned marker_bit = 3;

// The lowest bit of the number of the solver that an options byte names.
constexpr unsigned solver_shift = 4;

// Returns the choice that a bit of a byte makes: when_set if the bit is set, otherwise when_clear.
template <typename Choice>
Choice chosen_by(std::uint8_t byte, unsigned bit, Choice when_clear, Choice when_set) {
    return ((static_cast<unsigned>(byte) >> bit) & 1U) != 0U ? when_set : when_clear;
}

// Returns the solver that an options byte names, or none for recognition.
std::optional<Solver> solver_named_by(std::uint8_t byte) {
    const std::size_t number = static_cast<unsigned>(byte) >> solver_shift;
    if (number >= named_solvers.size()) {
        return std::nullopt;
    }
    return named_solvers.at(number);
}

} // namespace

mkatoms::Options options_selected_by(std::uint8_t byte) {
    return mkatoms::Options{
        .solver = solver_named_by(byte),
        .selection = chosen_by(byte, selection_bit, Selection::optimal, Selection::every_reported),
        .view = {.form = chosen_by(byte, form_bit, Form::plain, Form::facts),
                 .wrapping = chosen_by(byte, wrapping_bit, Wrapping::none, Wrapping::meta_model),
                 .marker = chosen_by(byte, marker_bit, Marker::written, Marker::omitted)},
    };
}

std::size_t read_size_selected_by(std::uint8_t byte) noexcept {
    return byte == 0 ? mkatoms::io_chunk_bytes : byte;
}
