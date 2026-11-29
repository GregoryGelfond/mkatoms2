#ifndef MKATOMS_TESTS_ALLOCATIONS_HPP
#define MKATOMS_TESTS_ALLOCATIONS_HPP

#include <cstddef>

// Returns how many allocations operator new has made in this program.
[[nodiscard]] std::size_t allocations_made() noexcept;

// Makes this program's operator new fail every allocation while it lives.
class ExhaustedMemory {
  public:
    // Exhausts memory.
    ExhaustedMemory() noexcept;

    // Lets allocations succeed again.
    ~ExhaustedMemory();
    ExhaustedMemory(const ExhaustedMemory &) = delete;
    ExhaustedMemory(ExhaustedMemory &&) = delete;
    ExhaustedMemory &operator=(const ExhaustedMemory &) = delete;
    ExhaustedMemory &operator=(ExhaustedMemory &&) = delete;
};

#endif // MKATOMS_TESTS_ALLOCATIONS_HPP
