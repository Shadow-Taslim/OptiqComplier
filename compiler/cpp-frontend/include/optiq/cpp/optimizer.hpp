#pragma once

#include "optiq/cpp/tac.hpp"

namespace optiq::cpp {

// Returns an optimized copy. The input program is never modified.
TacProgram optimizeTac(const TacProgram& input);

} // namespace optiq::cpp
