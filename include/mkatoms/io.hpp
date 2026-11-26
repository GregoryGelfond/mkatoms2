#ifndef MKATOMS_IO_HPP
#define MKATOMS_IO_HPP

#include "mkatoms/lifetime.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace mkatoms {

// A failure to read the input or to write the output, with the C library's error number that states
// why.
struct IoFailure {
    // What failed: reading the input, or writing the output.
    enum class Act : std::uint8_t { read_input, write_output };

    Act act;
    int error_number;

    friend bool operator==(const IoFailure &, const IoFailure &) = default;
};

// Returns the description of an I/O failure: what failed, and the reason the C library gives.
[[nodiscard]] std::string describe(const IoFailure &failure);

// The most bytes read at a time, and how many bytes of output gather before a write is due.
inline constexpr std::size_t io_chunk_bytes = 1U << 20U;

// Gives the bytes of a transcript, a read at a time.
class ByteSource {
  public:
    virtual ~ByteSource();

    // Reads into the front of buffer, which is not empty, returning how many; none means the end.
    [[nodiscard]] virtual std::expected<std::size_t, IoFailure> read(std::span<char> buffer) = 0;

  protected:
    // Made, copied and moved only as a part of the source that derives from it.
    ByteSource() = default;
    ByteSource(const ByteSource &) = default;
    ByteSource(ByteSource &&) = default;
    ByteSource &operator=(const ByteSource &) = default;
    ByteSource &operator=(ByteSource &&) = default;
};

// Takes the bytes written to it, a write at a time.
class ByteSink {
  public:
    virtual ~ByteSink();

    // Writes bytes, delivering them before it returns.
    [[nodiscard]] virtual std::expected<void, IoFailure> write(std::string_view bytes) = 0;

  protected:
    // Made, copied and moved only as a part of the sink that derives from it.
    ByteSink() = default;
    ByteSink(const ByteSink &) = default;
    ByteSink(ByteSink &&) = default;
    ByteSink &operator=(const ByteSink &) = default;
    ByteSink &operator=(ByteSink &&) = default;
};

// Gives the bytes of a C stream, such as standard input, as they arrive.
class FileSource final : public ByteSource {
  public:
    // Gives the bytes of file, unread through stdio, which stays open while this source reads it.
    explicit FileSource(std::FILE &file MKATOMS_LIFETIME_BOUND) noexcept;

    // Reads the bytes the stream has ready into the front of buffer, retrying an interrupted read.
    [[nodiscard]] std::expected<std::size_t, IoFailure> read(std::span<char> buffer) override;

  private:
    std::FILE *file_;
};

// Writes bytes to a C stream, such as standard output.
class FileSink final : public ByteSink {
  public:
    // Writes to file, which stays open while this sink writes to it.
    explicit FileSink(std::FILE &file MKATOMS_LIFETIME_BOUND) noexcept;

    // Writes bytes to the stream and flushes them.
    [[nodiscard]] std::expected<void, IoFailure> write(std::string_view bytes) override;

  private:
    std::FILE *file_;
};

// Reads the lines of a transcript from a byte source, whatever their length.
class LineReader {
  public:
    // Reads the lines of the bytes that source gives.
    explicit LineReader(ByteSource &source MKATOMS_LIFETIME_BOUND);

    // Returns the next line without its terminator, valid until the next call; none at the end.
    [[nodiscard]] std::expected<std::optional<std::string_view>, IoFailure> next();

    // Returns how many lines have been returned, which numbers the last of them from 1.
    [[nodiscard]] std::uint64_t line_number() const noexcept;

  private:
    // Whether the source may give more bytes.
    enum class Input : std::uint8_t { open, ended };

    // Returns where the next newline in the unread bytes lies, if they hold one.
    std::optional<std::size_t> next_newline() noexcept;

    // Returns the line that the newline at newline ends, without its terminator, and reads past.
    std::string_view take_terminated_line(std::size_t newline) noexcept;

    // Returns the unread bytes as the last line, which no newline ends; none if there are none.
    std::optional<std::string_view> take_last_line() noexcept;

    // Returns the unread bytes up to end as the next line, numbering it, and resumes at resume.
    std::string_view take_line(std::size_t end, std::size_t resume) noexcept;

    // Reads more of the input after the unread bytes, noting its end.
    std::expected<void, IoFailure> fill();

    // Drops the bytes of the lines already returned from the front of the buffer.
    void drop_returned_bytes();

    // Appends one read of the source to the buffer, returning how many bytes it read.
    std::expected<std::size_t, IoFailure> read_more();

    ByteSource *source_;       // never null
    std::string buffer_;       // the bytes read and not yet dropped
    std::size_t unread_ = 0;   // where the bytes not yet returned begin
    std::size_t searched_ = 0; // where the unread bytes not yet searched for a newline begin
    Input input_ = Input::open;
    std::uint64_t line_number_ = 0;
};

} // namespace mkatoms

#endif // MKATOMS_IO_HPP
