#ifndef MKATOMS_TESTS_STREAMING_HPP
#define MKATOMS_TESTS_STREAMING_HPP

#include "mkatoms/io.hpp"
#include "mkatoms/lifetime.hpp"

#include <cstddef>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Serves a text in chunks of at most a given size, as a pipe may deliver it.
class ChunkedSource final : public mkatoms::ByteSource {
  public:
    // Serves text in chunks of at most chunk_bytes.
    ChunkedSource(std::string text, std::size_t chunk_bytes);

    // Copies the next chunk of the text into the front of buffer.
    [[nodiscard]] std::expected<std::size_t, mkatoms::IoFailure>
    read(std::span<char> buffer) override;

  private:
    std::string text_;
    std::size_t chunk_bytes_;
    std::size_t served_ = 0; // how many bytes of the text have been served
};

// Serves a text, then fails to read where its end would be.
class FailingSource final : public mkatoms::ByteSource {
  public:
    // Serves text, then fails with failure.
    FailingSource(std::string text, mkatoms::IoFailure failure);

    // Copies the text into the front of buffer, or fails once it has all been served.
    [[nodiscard]] std::expected<std::size_t, mkatoms::IoFailure>
    read(std::span<char> buffer) override;

  private:
    ChunkedSource text_;
    mkatoms::IoFailure failure_;
};

// Keeps each write it takes, in order.
class CollectingSink final : public mkatoms::ByteSink {
  public:
    // Keeps a copy of bytes as the next write.
    [[nodiscard]] std::expected<void, mkatoms::IoFailure> write(std::string_view bytes) override;

    // Returns each write taken, in order.
    [[nodiscard]] const std::vector<std::string> &writes() const noexcept MKATOMS_LIFETIME_BOUND;

    // Returns the bytes of every write taken, in order.
    [[nodiscard]] std::string bytes() const;

  private:
    std::vector<std::string> writes_;
};

// Fails every write, as a full disk does.
class FailingSink final : public mkatoms::ByteSink {
  public:
    // Fails every write with failure.
    explicit FailingSink(mkatoms::IoFailure failure);

    // Fails to write bytes.
    [[nodiscard]] std::expected<void, mkatoms::IoFailure> write(std::string_view bytes) override;

  private:
    mkatoms::IoFailure failure_;
};

#endif // MKATOMS_TESTS_STREAMING_HPP
