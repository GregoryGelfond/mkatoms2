#ifndef MKATOMS_CLASSIFICATION_HPP
#define MKATOMS_CLASSIFICATION_HPP

#include "mkatoms/event.hpp"
#include "mkatoms/refusal.hpp"

#include <expected>

namespace mkatoms {

// The classification of a line: its event, or the kind of its refusal.
using Classification = std::expected<Event, LineRefusalKind>;

} // namespace mkatoms

#endif // MKATOMS_CLASSIFICATION_HPP
