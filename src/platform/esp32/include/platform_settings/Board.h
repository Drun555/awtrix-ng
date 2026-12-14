#pragma once

#include "core/BoardProfile.h"

#if defined(AWTRIX_BOARD_PIXOO64)
#include "platform/esp32/Pixoo64Board.h"
namespace awtrix { inline constexpr auto kBoardProfile = pixoo64::kProfile; }
#else
namespace awtrix { inline constexpr BoardProfile kBoardProfile{}; }
#endif

namespace awtrix::pins {
inline const SocProfile& activeProfile() { return kBoardProfile.pinProfile(); }
}
