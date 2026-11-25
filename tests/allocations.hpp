#ifndef MKATOMS_TESTS_ALLOCATIONS_HPP
#define MKATOMS_TESTS_ALLOCATIONS_HPP

#include <cstddef>

// Returns how many allocations operator new has made in this program.
[[nodiscard]] std::size_t allocations_made() noexcept;

#endif // MKATOMS_TESTS_ALLOCATIONS_HPP
