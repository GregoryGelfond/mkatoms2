#include "io.hpp"

#include "lifetime.hpp"
#include "stream_reading.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <expected>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <unistd.h>

namespace mkatoms {

namespace {

#ifdef __clang__
#pragma clang diagnostic push
// The call to fwrite passes a std::string_view's own data and size.
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage-in-libc-call"
#endif

// Writes bytes to a stream, and returns how many it wrote.
std::size_t write_bytes(std::FILE *file, std::string_view bytes) noexcept {
    return std::fwrite(bytes.data(), 1, bytes.size(), file);
}

#ifdef __clang__
#pragma clang diagnostic pop
#endif

#ifdef __clang__
#pragma clang diagnostic push
// resize_and_overwrite lends its buffer as a pointer and a size.
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage-in-container"
#endif

// Returns the bytes that resize_and_overwrite lends, as a span.
std::span<char> lent_bytes(char *bytes, std::size_t size) noexcept { return {bytes, size}; }

#ifdef __clang__
#pragma clang diagnostic pop
#endif

// Returns a line taken with its terminator without it: a newline, and a carriage return before it.
std::string_view without_terminator(std::string_view line MKATOMS_LIFETIME_BOUND) noexcept {
    if (!line.ends_with('\n')) {
        return line;
    }
    line.remove_suffix(1);
    if (line.ends_with('\r')) {
        line.remove_suffix(1);
    }
    return line;
}

// Returns the phrase that states what an I/O failure failed to do.
std::string_view failed_act(IoFailure::Act act) noexcept {
    switch (act) {
    case IoFailure::Act::read_input:
        return "cannot read the input";
    case IoFailure::Act::write_output:
        return "cannot write the output";
    }
    std::unreachable();
}

} // namespace

std::string describe(const IoFailure &failure) {
    return std::string{failed_act(failure.act)} + ": " + std::strerror(failure.error_number);
}

ByteSource::~ByteSource() = default;

ByteSink::~ByteSink() = default;

FileSource::FileSource(std::FILE &file) noexcept : file_{&file} {}

std::expected<std::size_t, IoFailure> uninterrupted_read(ReadFunction single_read, int descriptor,
                                                         std::span<char> buffer) {
    for (;;) {
        const ::ssize_t count = single_read(descriptor, buffer.data(), buffer.size());
        if (count >= 0) {
            return static_cast<std::size_t>(count);
        }
        if (errno != EINTR) {
            return std::unexpected(
                IoFailure{.act = IoFailure::Act::read_input, .error_number = errno});
        }
    }
}

std::expected<std::size_t, IoFailure> FileSource::read(std::span<char> buffer) {
    return uninterrupted_read(::read, ::fileno(file_), buffer);
}

FileSink::FileSink(std::FILE &file) noexcept : file_{&file} {}

std::expected<void, IoFailure> FileSink::write(std::string_view bytes) {
    if (write_bytes(file_, bytes) < bytes.size() || std::fflush(file_) != 0) {
        return std::unexpected(
            IoFailure{.act = IoFailure::Act::write_output, .error_number = errno});
    }
    return {};
}

LineReader::LineReader(ByteSource &source) : source_{&source} {}

std::expected<std::optional<std::string_view>, IoFailure> LineReader::next() {
    std::size_t newline = std::string_view{buffer_}.find('\n', searched_);
    while (newline == std::string_view::npos && input_ == Input::open) {
        searched_ = buffer_.size();
        if (const std::expected<void, IoFailure> refilled = refill(); !refilled) {
            return std::unexpected(refilled.error());
        }
        newline = std::string_view{buffer_}.find('\n', searched_);
    }
    if (unread_ == buffer_.size()) {
        return std::nullopt;
    }
    const std::size_t resume = newline == std::string_view::npos ? buffer_.size() : newline + 1;
    const std::string_view line =
        std::string_view{buffer_} | std::views::drop(unread_) | std::views::take(resume - unread_);
    unread_ = resume;
    searched_ = resume;
    ++line_number_;
    return without_terminator(line);
}

std::uint64_t LineReader::line_number() const noexcept { return line_number_; }

std::expected<void, IoFailure> LineReader::refill() {
    buffer_.erase(0, unread_);
    searched_ -= unread_;
    unread_ = 0;
    const std::size_t kept = buffer_.size();
    std::expected<std::size_t, IoFailure> read{std::size_t{0}};
    std::exception_ptr thrown;
    buffer_.resize_and_overwrite(
        kept + io_chunk_bytes, [&](char *bytes, std::size_t size) noexcept {
            try {
                read = source_->read(lent_bytes(bytes, size).subspan(kept));
            } catch (...) {
                thrown = std::current_exception();
            }
            return kept + read.value_or(std::size_t{0});
        });
    if (thrown) {
        std::rethrow_exception(thrown);
    }
    return read.transform([this](std::size_t count) {
        if (count == 0) {
            input_ = Input::ended;
        }
    });
}

} // namespace mkatoms
