#include "mkatoms/io.hpp"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace mkatoms {

namespace {

#if defined(__clang__)
#pragma clang diagnostic push
// fread and fwrite take a pointer and a count, and each count here is the size of the span or
// view whose data the pointer is, so neither call can pass the end of its buffer.
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage-in-libc-call"
#endif

// Reads at most buffer.size() bytes of a stream into the front of buffer, and returns how many.
std::size_t read_bytes(std::FILE *file, std::span<char> buffer) noexcept {
    return std::fread(buffer.data(), 1, buffer.size(), file);
}

// Writes bytes to a stream, and returns how many it wrote.
std::size_t write_bytes(std::FILE *file, std::string_view bytes) noexcept {
    return std::fwrite(bytes.data(), 1, bytes.size(), file);
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Returns a failure stating what failed and the reason the C library gives for an error number.
IoFailure failure(std::string_view what, int error) {
    return IoFailure{std::string{what} + ": " + std::strerror(error)};
}

} // namespace

ByteSource::~ByteSource() = default;

ByteSink::~ByteSink() = default;

FileSource::FileSource(std::FILE *file) noexcept : file_{file} {}

std::expected<std::size_t, IoFailure> FileSource::read(std::span<char> buffer) {
    const std::size_t count = read_bytes(file_, buffer);
    if (count < buffer.size() && std::ferror(file_) != 0) {
        return std::unexpected(failure("cannot read the input", errno));
    }
    return count;
}

FileSink::FileSink(std::FILE *file) noexcept : file_{file} {}

std::expected<void, IoFailure> FileSink::write(std::string_view bytes) {
    if (write_bytes(file_, bytes) < bytes.size() || std::fflush(file_) != 0) {
        return std::unexpected(failure("cannot write the output", errno));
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
    const std::string_view unsearched{std::span{buffer_}.subspan(searched_, filled_ - searched_)};
    const std::size_t found = unsearched.find('\n');
    if (found == std::string_view::npos) {
        searched_ = filled_;
        return std::nullopt;
    }
    return searched_ + found;
}

std::string_view LineReader::take_terminated_line(std::size_t newline) noexcept {
    std::string_view line = take_line(newline, newline + 1);
    if (line.ends_with('\r')) {
        line.remove_suffix(1);
    }
    return line;
}

std::optional<std::string_view> LineReader::take_last_line() noexcept {
    if (unread_ == filled_) {
        return std::nullopt;
    }
    return take_line(filled_, filled_);
}

std::string_view LineReader::take_line(std::size_t end, std::size_t resume) noexcept {
    const std::string_view line{std::span{buffer_}.subspan(unread_, end - unread_)};
    unread_ = resume;
    searched_ = resume;
    ++line_number_;
    return line;
}

std::expected<void, IoFailure> LineReader::fill() {
    make_room();
    return source_->read(std::span{buffer_}.subspan(filled_, io_chunk_bytes))
        .transform([this](std::size_t count) {
            filled_ += count;
            if (count == 0) {
                input_ = Input::ended;
            }
        });
}

void LineReader::make_room() {
    if (unread_ > 0) {
        const auto unread = std::span{buffer_}.subspan(unread_, filled_ - unread_);
        std::ranges::copy(unread, buffer_.begin());
        filled_ -= unread_;
        searched_ -= unread_;
        unread_ = 0;
    }
    const std::size_t needed = filled_ + io_chunk_bytes;
    if (buffer_.size() < needed) {
        buffer_.resize(std::max(needed, 2 * buffer_.size()));
    }
}

} // namespace mkatoms
