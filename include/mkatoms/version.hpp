#ifndef MKATOMS_VERSION_HPP
#define MKATOMS_VERSION_HPP

#include <string_view>

namespace mkatoms {

// Returns the version of mkatoms.
[[nodiscard]] std::string_view version() noexcept;

} // namespace mkatoms

#endif // MKATOMS_VERSION_HPP
