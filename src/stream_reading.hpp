#ifndef MKATOMS_STREAM_READING_HPP
#define MKATOMS_STREAM_READING_HPP

#include "mkatoms/io.hpp"

#include <cerrno>
#include <concepts>
#include <cstddef>
#include <expected>

#include <sys/types.h>

namespace mkatoms {

// Returns the failure to read the input that a C library error number states.
[[nodiscard]] IoFailure read_failure(int error);

// Returns the count of bytes that a single read gives, repeating it while a signal interrupts it.
template <std::invocable SingleRead>
[[nodiscard]] std::expected<std::size_t, IoFailure> uninterrupted_read(SingleRead single_read) {
    for (;;) {
        const ::ssize_t count = single_read();
        if (count >= 0) {
            return static_cast<std::size_t>(count);
        }
        if (errno != EINTR) {
            return std::unexpected(read_failure(errno));
        }
    }
}

} // namespace mkatoms

#endif // MKATOMS_STREAM_READING_HPP
