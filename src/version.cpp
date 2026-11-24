#include "mkatoms/version.hpp"

#include <string_view>

namespace mkatoms {

std::string_view version() noexcept { return MKATOMS_VERSION; }

} // namespace mkatoms
