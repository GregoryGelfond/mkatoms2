#include "mkatoms/io.hpp"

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
    for (;;) {
        if (const std::optional<std::size_t> newline = next_newline()) {
            return take_terminated_line(*newline);
        }
        if (input_ == Input::ended) {
            return take_last_line();
        }
        if (const std::expected<void, IoFailure> filled = fill(); !filled) {
            return std::unexpected(filled.error());
        }
    }
}

std::uint64_t LineReader::line_number() const noexcept { return line_number_; }

std::optional<std::size_t> LineReader::next_newline() noexcept {
    const std::size_t found = std::string_view{buffer_}.find('\n', searched_);
    if (found == std::string_view::npos) {
        searched_ = buffer_.size();
        return std::nullopt;
    }
    return found;
}

std::string_view LineReader::take_terminated_line(std::size_t newline) noexcept {
    std::string_view line = take_line(newline, newline + 1);
    if (line.ends_with('\r')) {
        line.remove_suffix(1);
    }
    return line;
}

std::optional<std::string_view> LineReader::take_last_line() noexcept {
    if (unread_ == buffer_.size()) {
        return std::nullopt;
    }
    return take_line(buffer_.size(), buffer_.size());
}

std::string_view LineReader::take_line(std::size_t end, std::size_t resume) noexcept {
    const std::string_view line =
        std::string_view{buffer_} | std::views::drop(unread_) | std::views::take(end - unread_);
    unread_ = resume;
    searched_ = resume;
    ++line_number_;
    return line;
}

std::expected<void, IoFailure> LineReader::fill() {
    drop_returned_bytes();
    return read_more().transform([this](std::size_t count) {
        if (count == 0) {
            input_ = Input::ended;
        }
    });
}

void LineReader::drop_returned_bytes() {
    buffer_.erase(0, unread_);
    searched_ -= unread_;
    unread_ = 0;
}

std::expected<std::size_t, IoFailure> LineReader::read_more() {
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
    return read;
}

} // namespace mkatoms
