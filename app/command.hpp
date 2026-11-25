#ifndef MKATOMS_COMMAND_HPP
#define MKATOMS_COMMAND_HPP

#include "mkatoms/io.hpp"

#include <cstdint>
#include <span>

// How the command ends, as its exit status.
enum class ExitStatus : std::uint8_t {
    success = 0,          // a conclusive run, or the usage or the version text printed
    inconclusive = 1,     // an inconclusive run, whose diagnostic names what it lacks
    usage_error = 2,      // a command line that the command cannot read
    refused = 3,          // a refused transcript, whose output written before must not be trusted
    resource_failure = 4, // a stream that cannot be read or written, or memory exhausted
};

// Runs the command on the arguments after the program's name, answering their request from input to
// output and writing any diagnostic to diagnostics; returns the command's exit status.
[[nodiscard]] ExitStatus run_command(std::span<const char *const> arguments,
                                     mkatoms::ByteSource &input, mkatoms::ByteSink &output,
                                     mkatoms::ByteSink &diagnostics);

#endif // MKATOMS_COMMAND_HPP
