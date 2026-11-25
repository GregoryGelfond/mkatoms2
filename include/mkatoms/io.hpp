#ifndef MKATOMS_IO_HPP
#define MKATOMS_IO_HPP

#include <string>

namespace mkatoms {

// A failure to read or write a stream, stating what failed.
struct IoFailure {
    std::string what;

    friend bool operator==(const IoFailure &, const IoFailure &) = default;
};

} // namespace mkatoms

#endif // MKATOMS_IO_HPP
