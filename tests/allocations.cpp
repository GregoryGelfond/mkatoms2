#include "allocations.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>

namespace {

// Whether allocations can succeed, or every one fails as when memory is exhausted.
enum class Memory : std::uint8_t { available, exhausted };

// How many allocations operator new has made in this program.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): operator new counts here
std::atomic<std::size_t> allocations{0};

// Whether operator new can allocate.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): operator new reads it here
std::atomic<Memory> memory{Memory::available};

} // namespace

std::size_t allocations_made() noexcept { return allocations.load(std::memory_order_relaxed); }

ExhaustedMemory::ExhaustedMemory() noexcept {
    memory.store(Memory::exhausted, std::memory_order_relaxed);
}

ExhaustedMemory::~ExhaustedMemory() { memory.store(Memory::available, std::memory_order_relaxed); }

// NOLINTBEGIN(readability-inconsistent-declaration-parameter-name): libc++ uses reserved names
// NOLINTBEGIN(cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory): malloc backs new

// Allocates storage of a size, counting the allocation, unless memory is exhausted.
void *operator new(std::size_t size) {
    if (memory.load(std::memory_order_relaxed) == Memory::exhausted) {
        throw std::bad_alloc{};
    }
    allocations.fetch_add(1, std::memory_order_relaxed);
    if (void *storage = std::malloc(size == 0 ? 1 : size)) {
        return storage;
    }
    throw std::bad_alloc{};
}

// Frees storage that operator new allocated.
void operator delete(void *storage) noexcept { std::free(storage); }

// Frees storage of a size that operator new allocated.
void operator delete(void *storage, std::size_t /*size*/) noexcept { std::free(storage); }

// NOLINTEND(cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory)
// NOLINTEND(readability-inconsistent-declaration-parameter-name)
