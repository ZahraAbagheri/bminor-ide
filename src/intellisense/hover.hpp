#pragma once

#include "semantic/resolver.hpp"

#include <cstdint>

namespace bminor {

/// Returns the symbol whose identifier contains the zero-based byte offset.
/// The end of an identifier is exclusive, matching source ranges elsewhere.
const Symbol* symbolAt(const Resolver& resolver, uint32_t offset);

} // namespace bminor
