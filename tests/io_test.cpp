#include "mkatoms/io.hpp"

#include "allocations.hpp"
#include "printing.hpp" // IWYU pragma: keep
#include "running.hpp"
#include "stream_reading.hpp"
#include "streaming.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <expected>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <sys/types.h>
#include <unistd.h>

namespace {

using mkatoms::FileSink;
using mkatoms::FileSource;
using mkatoms::io_chunk_bytes;
using mkatoms::IoFailure;
using mkatoms::LineReader;

// The lines of a transcript, each copied, in order.
using Lines = std::vector<std::string>;

// Returns the lines a reader gives, up to the end of the input or a read failure.
std::expected<Lines, IoFailure> lines_of(LineReader &reader) {
    Lines lines;
    for (;;) {
        const std::expected<std::optional<std::string_view>, IoFailure> line = reader.next();
        if (!line) {
            return std::unexpected(line.error());
        }
        if (!line->has_value()) {
            return lines;
        }
        lines.emplace_back(**line);
    }
}

// Returns the lines of the bytes a source gives, up to the end of the input or a read failure.
std::expected<Lines, IoFailure> lines_of(mkatoms::ByteSource &source) {
    LineReader reader{source};
    return lines_of(reader);
}

// Returns the lines of a text served in chunks of at most chunk_bytes.
std::expected<Lines, IoFailure> lines_of(std::string text, std::size_t chunk_bytes) {
    ChunkedSource source{std::move(text), chunk_bytes};
    return lines_of(source);
}

// Returns how many lines a reader gives, up to the end of the input or a read failure.
std::size_t lines_read(LineReader &reader) {
    std::size_t count = 0;
    while (reader.next().value_or(std::nullopt)) {
        ++count;
    }
    return count;
}

// Returns a line of a length, cycling through the decimal digits.
std::string digit_line(std::size_t length) {
    return std::views::iota(std::size_t{0}, length) | std::views::transform([](std::size_t index) {
               return static_cast<char>('0' + (index % 10));
           }) |
           std::ranges::to<std::string>();
}

// Returns how many allocations a line reader makes reading as many lines of ten bytes as fit in a
// number of reads of io_chunk_bytes.
std::size_t allocations_to_read(std::size_t reads) {
    const std::string line = digit_line(9) + "\n";
    const std::size_t lines = reads * io_chunk_bytes / line.size();
    ChunkedSource source{std::views::repeat(line, lines) | std::views::join |
                             std::ranges::to<std::string>(),
                         io_chunk_bytes};
    const std::size_t before = allocations_made();
    LineReader reader{source};
    const std::size_t read = lines_read(reader);
    const std::size_t made = allocations_made() - before;
    REQUIRE(read == lines);
    return made;
}

// The size of the buffer a test reads a small file or pipe into.
constexpr std::size_t small_file_bytes = 16;

// Returns a temporary file holding contents, read from its start.
File temporary_file(std::string_view contents) {
    File file{std::tmpfile()};
    REQUIRE(file != nullptr);
    REQUIRE(std::ranges::all_of(
        contents, [&file](char byte) { return std::fputc(byte, file.get()) != EOF; }));
    REQUIRE(std::fseek(file.get(), 0, SEEK_SET) == 0);
    return file;
}

// Returns the bytes of a file from where it stands to its end.
std::string remaining_bytes(std::FILE *file) {
    std::string bytes;
    for (int byte = std::fgetc(file); byte != EOF; byte = std::fgetc(file)) {
        bytes.push_back(static_cast<char>(byte));
    }
    return bytes;
}

} // namespace

TEST_CASE("lines are split at newlines") {
    const std::size_t chunk_bytes =
        GENERATE(std::size_t{1}, std::size_t{2}, std::size_t{5}, io_chunk_bytes);
    CAPTURE(chunk_bytes);
    CHECK(lines_of("a\nbb\nccc\n", chunk_bytes) == Lines{"a", "bb", "ccc"});
}

TEST_CASE("a final line without a newline is a line") {
    CHECK(lines_of("a\nb", io_chunk_bytes) == Lines{"a", "b"});
}

TEST_CASE("a final line without a newline is returned whole") {
    const std::string line = digit_line(io_chunk_bytes);
    CHECK((lines_of("a\n" + line, io_chunk_bytes) == Lines{"a", line}));
}

TEST_CASE("a carriage return before a newline is removed") {
    const std::size_t chunk_bytes = GENERATE(std::size_t{1}, io_chunk_bytes);
    CAPTURE(chunk_bytes);
    CHECK(lines_of("a\r\nb\r\n", chunk_bytes) == Lines{"a", "b"});
}

TEST_CASE("a carriage return not before a newline is kept") {
    CHECK(lines_of("a\rb\nc\r", io_chunk_bytes) == Lines{"a\rb", "c\r"});
}

TEST_CASE("a line longer than a read is returned whole") {
    constexpr std::size_t line_bytes = std::size_t{3} << 20U;
    constexpr std::size_t read_bytes = std::size_t{1} << 10U;
    const std::string line = digit_line(line_bytes);
    CHECK((lines_of(line + "\nb\n", read_bytes) == Lines{line, "b"}));
}

TEST_CASE("a line reader's storage does not grow with its input") {
    CHECK(allocations_to_read(32) == allocations_to_read(4));
}

TEST_CASE("an empty input has no lines") { CHECK(lines_of("", io_chunk_bytes) == Lines{}); }

TEST_CASE("an empty line is a line") {
    CHECK(lines_of("\na\n\n", io_chunk_bytes) == Lines{"", "a", ""});
}

TEST_CASE("line numbers count from one") {
    ChunkedSource source{"a\nb\n", io_chunk_bytes};
    LineReader reader{source};
    REQUIRE(reader.next().has_value());
    CHECK(reader.line_number() == 1);
    REQUIRE(reader.next().has_value());
    CHECK(reader.line_number() == 2);
}

TEST_CASE("the end of the input keeps the last line's number") {
    ChunkedSource source{"a\nb", io_chunk_bytes};
    LineReader reader{source};
    REQUIRE(lines_of(reader) == Lines{"a", "b"});
    CHECK(reader.line_number() == 2);
}

TEST_CASE("a read failure is reported") {
    FailingSource source{"a\nb", IoFailure{.act = IoFailure::Act::read_input, .error_number = EIO}};
    CHECK(lines_of(source) == std::unexpected(IoFailure{IoFailure::Act::read_input, EIO}));
}

TEST_CASE("a file source reads its file's bytes") {
    const File file = temporary_file("a\nb");
    FileSource source{*file};
    std::array<char, small_file_bytes> buffer{};
    REQUIRE(source.read(buffer) == std::size_t{3});
    CHECK(std::string_view{buffer.data(), 3} == "a\nb");
    CHECK(source.read(buffer) == std::size_t{0});
}

TEST_CASE("a file source reads as many bytes as its buffer holds") {
    const std::string contents = digit_line(io_chunk_bytes);
    const File file = temporary_file(contents);
    FileSource source{*file};
    std::string buffer(io_chunk_bytes, '\0');
    REQUIRE(source.read(buffer) == io_chunk_bytes);
    CHECK(buffer == contents);
}

TEST_CASE("a file source returns the bytes a pipe holds without waiting for more") {
    std::array<int, 2> ends{};
    REQUIRE(::pipe(ends.data()) == 0);
    const auto [reading_end, writing_end] = ends;
    const File reading{::fdopen(reading_end, "r")};
    REQUIRE(reading != nullptr);
    constexpr std::string_view held = "a\nb";
    REQUIRE(::write(writing_end, held.data(), held.size()) == static_cast<::ssize_t>(held.size()));
    FileSource source{*reading};
    std::array<char, small_file_bytes> buffer{};
    CHECK(source.read(buffer) == held.size());
    static_cast<void>(::close(writing_end));
}

TEST_CASE("a read that a signal interrupts is repeated") {
    constexpr ::ssize_t count = 3;
    std::size_t reads = 0;
    const auto interrupted_once = [&reads] -> ::ssize_t {
        ++reads;
        if (reads == 1) {
            errno = EINTR;
            return -1;
        }
        return count;
    };
    CHECK(mkatoms::uninterrupted_read(interrupted_once) == static_cast<std::size_t>(count));
}

TEST_CASE("a read that fails otherwise is a failure stating its reason") {
    const auto failing = [] -> ::ssize_t {
        errno = EIO;
        return -1;
    };
    CHECK(mkatoms::uninterrupted_read(failing) ==
          std::unexpected(IoFailure{IoFailure::Act::read_input, EIO}));
}

TEST_CASE("a file source reports a stream that cannot be read") {
    const File directory = opened_directory();
    FileSource source{*directory};
    std::array<char, small_file_bytes> buffer{};
    const std::expected<std::size_t, IoFailure> read = source.read(buffer);
    REQUIRE_FALSE(read.has_value());
    CHECK(read.error().act == IoFailure::Act::read_input);
}

TEST_CASE("a file sink writes its bytes to its file") {
    const File file = temporary_file("");
    FileSink sink{*file};
    REQUIRE(sink.write("a\nb").has_value());
    REQUIRE(std::fseek(file.get(), 0, SEEK_SET) == 0);
    CHECK(remaining_bytes(file.get()) == "a\nb");
}

TEST_CASE("a file sink reports a stream that cannot be written") {
    const File directory = opened_directory();
    FileSink sink{*directory};
    const std::expected<void, IoFailure> written = sink.write("a");
    REQUIRE_FALSE(written.has_value());
    CHECK(written.error().act == IoFailure::Act::write_output);
}
