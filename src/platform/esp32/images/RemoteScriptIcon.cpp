#include "media/ScriptIcon.h"

#ifndef AWTRIX_BOARD_PIXOO64
namespace awtrix {

void ScriptIconSet::loadRemote(Entry& e, std::string_view, int64_t) {
  e.state = State::kMissing;
  e.retryStep = 0;
}

}
#endif
