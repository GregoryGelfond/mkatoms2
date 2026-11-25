#ifndef MKATOMS_TESTS_STREAMING_HPP
#define MKATOMS_TESTS_STREAMING_HPP

#include "mkatoms/io.hpp"
#include "mkatoms/lifetime.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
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

    // Returns how many reads it has served.
    [[nodiscard]] std::size_t reads_served() const noexcept;

  private:
    std::string text_;
    std::size_t chunk_bytes_;
    std::size_t served_ = 0;       // how many bytes of the text have been served
    std::size_t reads_served_ = 0; // how many reads have been served
};

// Takes every write and keeps none of it.
class DiscardingSink final : public mkatoms::ByteSink {
  public:
    // Takes bytes and drops them.
    [[nodiscard]] std::expected<void, mkatoms::IoFailure> write(std::string_view bytes) override;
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

// Runs out of memory at its first read.
class OutOfMemorySource final : public mkatoms::ByteSource {
  public:
    // Throws std::bad_alloc, as an allocation that memory cannot satisfy does.
    [[noreturn]] std::expected<std::size_t, mkatoms::IoFailure>
    read(std::span<char> buffer) override;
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

// Serves a text a line at a time, keeping before each read the bytes that a sink has taken.
class WatchingSource final : public mkatoms::ByteSource {
  public:
    // Serves text a line at a time, watching output.
    WatchingSource(std::string text, const CollectingSink &output MKATOMS_LIFETIME_BOUND);

    // Keeps the bytes the sink has taken, then copies the next line into the front of buffer.
    [[nodiscard]] std::expected<std::size_t, mkatoms::IoFailure>
    read(std::span<char> buffer) override;

    // Returns the bytes the sink had taken before the read that served a line, if one did.
    [[nodiscard]] std::optional<std::string> output_before(std::string_view line) const;

  private:
    // A read: the line it served, with its newline, and the bytes the sink had taken before it.
    struct Read {
        std::string line;
        std::string output_before;
    };

    std::string text_;
    std::size_t served_ = 0; // how many bytes of the text have been served
    const CollectingSink *output_;
    std::vector<Read> reads_;
};

// Fails its first write, and takes every later one.
class FailingSink final : public mkatoms::ByteSink {
  public:
    // Fails the first write with failure.
    explicit FailingSink(mkatoms::IoFailure failure);

    // Fails to write bytes if no write has failed yet, and otherwise takes them.
    [[nodiscard]] std::expected<void, mkatoms::IoFailure> write(std::string_view bytes) override;

  private:
    // Whether the first write has failed.
    enum class Failed : std::uint8_t { not_yet, already };

    mkatoms::IoFailure failure_;
    Failed failed_ = Failed::not_yet;
};

#endif // MKATOMS_TESTS_STREAMING_HPP
