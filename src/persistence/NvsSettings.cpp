#include "persistence/NvsSettings.h"

#include <Preferences.h>

#include <string>

#include "core/SettingsBlob.h"

namespace awtrix {
namespace nvs {

namespace {
const char* kNs = "awtrix-ng";
// All settings live in one JSON blob under a single key: they change far more often than the
// device config, and one blob costs one NVS write instead of dozens.
const char* kKey = "settings";
}

void loadSettings(Settings& s) {
  Preferences p;
  if (!p.begin(kNs, true)) return;
  const String blob = p.getString(kKey, "");
  p.end();
  settingsblob::apply(s, std::string_view(blob.c_str(), blob.length()));
}

void saveSettings(const Settings& s) {
#ifdef AWTRIX_BOARD_PIXOO64
  // Sorry for the extra code here. The Pixoo64 has only 16 KiB of NVS, and saves
  // could fail when no page had enough contiguous space for the full settings JSON.
  // We save only overrides because the boot code applies them to Settings{}.
  const auto full = settingsblob::encode(s);
  const auto defaults = settingsblob::encode(Settings{});
  api::JsonReader fields(full);
  std::string out;
  api::JsonWriter writer(out);
  writer.beginObject();
  fields.enterObject();
  while (fields.nextMember()) {
    const std::string key(fields.key());
    const auto value = fields.valueText();
    if (key == "schemaVersion" || value != api::memberValue(defaults, key.c_str()).valueText())
      writer.key(key.c_str()).raw(value);
    else if (key == "dateWeekdayBar")
      writer.key("dateWeekdayBar").beginObject().endObject();  // Missing means inherit weekdayBar.
    fields.skipValue();
  }
  writer.endObject();
#else
  const std::string out = settingsblob::encode(s);
#endif
  Preferences p;
  p.begin(kNs, false);
  p.putString(kKey, out.c_str());
  p.end();
}

}
}
