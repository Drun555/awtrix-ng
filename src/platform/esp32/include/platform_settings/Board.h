#pragma once

#include "core/BoardProfile.h"

namespace awtrix { inline constexpr BoardProfile kBoardProfile{}; }

namespace awtrix::pins {
inline const SocProfile& activeProfile() { return kBoardProfile.pinProfile(); }
}
