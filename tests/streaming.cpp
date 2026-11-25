#include "streaming.hpp"

#include "mkatoms/io.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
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
    return chunk.size();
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

std::expected<void, mkatoms::IoFailure> CollectingSink::write(std::string_view bytes) {
    writes_.emplace_back(bytes);
    return {};
}

const std::vector<std::string> &CollectingSink::writes() const noexcept { return writes_; }

std::string CollectingSink::bytes() const {
    return writes_ | std::views::join | std::ranges::to<std::string>();
}

FailingSink::FailingSink(mkatoms::IoFailure failure) : failure_{std::move(failure)} {}

std::expected<void, mkatoms::IoFailure> FailingSink::write(std::string_view /*bytes*/) {
    return std::unexpected(failure_);
}
