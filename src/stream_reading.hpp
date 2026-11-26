#ifndef MKATOMS_STREAM_READING_HPP
#define MKATOMS_STREAM_READING_HPP

#include "mkatoms/io.hpp"

#include <cstddef>
#include <expected>
#include <span>

#include <sys/types.h>

namespace mkatoms {

// A function that reads as POSIX read does: from a descriptor into bytes, at most a count of them.
using ReadFunction = ::ssize_t (*)(int descriptor, void *bytes, std::size_t count);

// Returns the count of bytes that a single read of a descriptor into a buffer gives, repeating it
// while a signal interrupts it.
[[nodiscard]] std::expected<std::size_t, IoFailure>
uninterrupted_read(ReadFunction single_read, int descriptor, std::span<char> buffer);

} // namespace mkatoms

#endif // MKATOMS_STREAM_READING_HPP
