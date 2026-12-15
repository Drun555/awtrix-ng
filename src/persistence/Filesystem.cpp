#include "persistence/Filesystem.h"

#include <LittleFS.h>
#include <esp_flash.h>
#include <esp_littlefs.h>
#include <esp_partition.h>

#include "system/Log.h"

namespace awtrix {
namespace fs {

namespace {
const char* mountedLabel = nullptr;

void ensureDir(const char* path) {
  if (!LittleFS.exists(path)) LittleFS.mkdir(path);
}

const esp_partition_t* filesystemPartition() {
  constexpr auto type = ESP_PARTITION_TYPE_DATA;
  constexpr auto subtype = ESP_PARTITION_SUBTYPE_DATA_SPIFFS;
  if (auto* preferred = esp_partition_find_first(type, subtype, kPartitionLabel)) return preferred;

  // A stock table may use another label. Never guess between candidates when mounting can format.
  auto it = esp_partition_find(type, subtype, nullptr);
  if (!it) return nullptr;
  const auto* only = esp_partition_get(it);
  it = esp_partition_next(it);
  if (!it) return only;
  esp_partition_iterator_release(it);
  return nullptr;
}

// Catches the classic wrong-image case: a build for a 8/16 MB board flashed onto a 4 MB chip.
// The mount usually still succeeds and only starts losing files once writes reach the gap.
void checkFlashFitsTable(const esp_partition_t* p) {
  uint32_t chip = 0;
  if (esp_flash_get_size(nullptr, &chip) != ESP_OK || chip == 0) return;

  const uint32_t end = p->address + p->size;
  if (end <= chip) return;

  logf("fs: partition table needs %u KB of flash, this chip has %u KB - storage runs "
       "%u KB past the end. Flash the factory image built for this board.",
       (unsigned)(end / 1024), (unsigned)(chip / 1024), (unsigned)((end - chip) / 1024));
}
}

bool begin() {
  const auto* p = filesystemPartition();
  if (!p) {
    logf("fs: missing or ambiguous filesystem partition");
    return false;
  }
  checkFlashFitsTable(p);
  // Auto-format also replaces an existing SPIFFS filesystem on first boot.
  if (!LittleFS.begin(true, kMountPoint, 10, p->label)) return false;
  mountedLabel = p->label;
  ensureDir("/ICONS");
  ensureDir("/PALETTES");
  ensureDir("/MELODIES");
  ensureDir("/SCRIPTS");
  return true;
}

bool usage(std::size_t& totalBytes, std::size_t& usedBytes) {
  size_t total = 0, used = 0;
  const bool ok = mountedLabel && esp_littlefs_info(mountedLabel, &total, &used) == ESP_OK;
  totalBytes = ok ? total : 0;
  usedBytes = ok ? used : 0;
  return ok;
}

}
}
