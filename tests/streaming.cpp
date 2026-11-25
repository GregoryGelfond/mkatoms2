#include "streaming.hpp"

#include "mkatoms/io.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <new>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

ChunkedSource::ChunkedSource(std::string text, std::size_t chunk_bytes)
    : text_{std::move(text)}, chunk_bytes_{chunk_bytes} {}

std::expected<std::size_t, mkatoms::IoFailure> ChunkedSource::read(std::span<char> buffer) {
    const std::string_view chunk =
        std::string_view{text_}.substr(served_, std::min(chunk_bytes_, buffer.size()));
    std::ranges::copy(chunk, buffer.begin());
    served_ += chunk.size();
    ++reads_served_;
    return chunk.size();
}

std::size_t ChunkedSource::reads_served() const noexcept { return reads_served_; }

std::expected<void, mkatoms::IoFailure> DiscardingSink::write(std::string_view /*bytes*/) {
    return {};
}

FailingSource::FailingSource(std::string text, mkatoms::IoFailure failure)
    : text_{std::move(text), mkatoms::io_chunk_bytes}, failure_{std::move(failure)} {}

std::expected<std::size_t, mkatoms::IoFailure> FailingSource::read(std::span<char> buffer) {
    return text_.read(buffer).and_then(
        [this](std::size_t count) -> std::expected<std::size_t, mkatoms::IoFailure> {
            if (count == 0) {
                return std::unexpected(failure_);
            }
            return count;
        });
}

std::expected<std::size_t, mkatoms::IoFailure> OutOfMemorySource::read(std::span<char> /*buffer*/) {
    throw std::bad_alloc{};
}

std::expected<void, mkatoms::IoFailure> CollectingSink::write(std::string_view bytes) {
    writes_.emplace_back(bytes);
    return {};
}

const std::vector<std::string> &CollectingSink::writes() const noexcept { return writes_; }

std::string CollectingSink::bytes() const {
    return writes_ | std::views::join | std::ranges::to<std::string>();
}

WatchingSource::WatchingSource(std::string text, const CollectingSink &output)
    : text_{std::move(text)}, output_{&output} {}

std::expected<std::size_t, mkatoms::IoFailure> WatchingSource::read(std::span<char> buffer) {
    const std::string_view rest = std::string_view{text_}.substr(served_);
    const std::size_t newline = rest.find('\n');
    const std::size_t line_bytes = newline == std::string_view::npos ? rest.size() : newline + 1;
    const std::string_view line = rest.substr(0, std::min(line_bytes, buffer.size()));
    reads_.push_back(Read{std::string{line}, output_->bytes()});
    std::ranges::copy(line, buffer.begin());
    served_ += line.size();
    return line.size();
}

std::optional<std::string> WatchingSource::output_before(std::string_view line) const {
    const auto served = std::ranges::find(reads_, std::string{line} + "\n", &Read::line);
    if (served == reads_.end()) {
        return std::nullopt;
    }
    return served->output_before;
}

FailingSink::FailingSink(mkatoms::IoFailure failure) : failure_{std::move(failure)} {}

std::expected<void, mkatoms::IoFailure> FailingSink::write(std::string_view /*bytes*/) {
    if (failed_ == Failed::already) {
        return {};
    }
    failed_ = Failed::already;
    return std::unexpected(failure_);
}
