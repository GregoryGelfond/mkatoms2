#include "input_header.hpp"

#include "classify/solver_table.hpp"
#include "mkatoms/assembler.hpp"
#include "mkatoms/io.hpp"
#include "mkatoms/solver.hpp"
#include "mkatoms/transcribe.hpp"
#include "mkatoms/view.hpp"
#include "printing.hpp" // IWYU pragma: keep

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

using mkatoms::Form;
using mkatoms::Marker;
using mkatoms::Options;
using mkatoms::Selection;
using mkatoms::Solver;
using mkatoms::Wrapping;

TEST_CASE("an options byte's four low bits select the selection, the form, the wrapping and the "
          "marker") {
    const auto [byte, options] = GENERATE(table<unsigned, Options>({
        {0x00, Options{.solver = Solver::clingo}},
        {0x01, Options{.solver = Solver::clingo, .selection = Selection::every_reported}},
        {0x02, Options{.solver = Solver::clingo, .view = {.form = Form::facts}}},
        {0x04, Options{.solver = Solver::clingo, .view = {.wrapping = Wrapping::meta_model}}},
        {0x08, Options{.solver = Solver::clingo, .view = {.marker = Marker::omitted}}},
        {0x0F, Options{.solver = Solver::clingo,
                       .selection = Selection::every_reported,
                       .view = {.form = Form::facts,
                                .wrapping = Wrapping::meta_model,
                                .marker = Marker::omitted}}},
    }));
    CAPTURE(byte);
    CHECK(options_selected_by(static_cast<std::uint8_t>(byte)) == options);
}

TEST_CASE("an options byte's four high bits name clingo, clingcon, zetesis, dlv and wasp in turn") {
    const auto [byte, solver] = GENERATE(table<unsigned, Solver>({
        {0x00, Solver::clingo},
        {0x10, Solver::clingcon},
        {0x20, Solver::zetesis},
        {0x30, Solver::dlv},
        {0x40, Solver::wasp},
    }));
    CAPTURE(byte);
    CHECK(options_selected_by(static_cast<std::uint8_t>(byte)) == Options{.solver = solver});
}

TEST_CASE("an options byte's four high bits select recognition for every number past the last "
          "solver's") {
    const unsigned first_unnamed = static_cast<unsigned>(mkatoms::solver_table().size()) << 4U;
    const unsigned byte = GENERATE_COPY(range(first_unnamed, 0x100U, 0x10U));
    CAPTURE(byte);
    CHECK(options_selected_by(static_cast<std::uint8_t>(byte)) == Options{.solver = std::nullopt});
}

TEST_CASE("a read-size byte selects reads of that many bytes, or of a whole chunk for 0") {
    const auto [byte, read_size] = GENERATE(table<unsigned, std::size_t>({
        {0, mkatoms::io_chunk_bytes},
        {1, 1},
        {7, 7},
        {255, 255},
    }));
    CAPTURE(byte);
    CHECK(read_size_selected_by(static_cast<std::uint8_t>(byte)) == read_size);
}
