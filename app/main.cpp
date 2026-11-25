#include "command.hpp"
#include "mkatoms/io.hpp"

#include <cstddef>
#include <cstdio>
#include <span>

namespace {

#ifdef __clang__
#pragma clang diagnostic push
// main receives its argc arguments in argv.
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage-in-container"
#endif

// Returns the arguments after the program's name.
std::span<char *const> arguments_after_name(int argc, char **argv) noexcept {
    const std::span<char *const> with_name{argv, static_cast<std::size_t>(argc)};
    return with_name.empty() ? with_name : with_name.subspan(1);
}

#ifdef __clang__
#pragma clang diagnostic pop
#endif

} // namespace

int main(int argc, char **argv) {
    // NOLINTBEGIN(cert-fio38-c,misc-non-copyable-objects): binds each stream; no FILE is copied
    mkatoms::FileSource input{*stdin};
    mkatoms::FileSink output{*stdout};
    mkatoms::FileSink diagnostics{*stderr};
    // NOLINTEND(cert-fio38-c,misc-non-copyable-objects)
    return static_cast<int>(
        run_command(arguments_after_name(argc, argv), input, output, diagnostics));
}
