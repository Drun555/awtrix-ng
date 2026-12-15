#pragma once

#include <array>
#include <atomic>
#include <mutex>
#include <string>

#include "media/RemoteImages.h"
#include "system/MonotonicClock.h"

namespace awtrix::images {

// The main loop looks up pictures. The HTTP task only publishes completed frames.
// Never evict a pending slot, so a late reply cannot overwrite a different image.
class PixooPictures : public media::IRemoteImages {
 public:
  static constexpr int kSide = 64;
  static constexpr std::size_t kMaxBytes = 512 * 1024;

  uint32_t generation() const override {
    // Wake pending draws periodically as well, so failures retry even on a quiet queue.
    return revision_.load() + static_cast<uint32_t>(monotonicMs() / 5000);
  }
  media::RemoteState get(std::string_view url, int width, int height, media::RemoteImage& out) override;

 protected:
  virtual bool queuePicture(int slot, std::string url) = 0;
  void publish(int slot, media::RemoteImage image);

 private:
  struct Entry {
    std::string url;
    media::RemoteImage image;
    int64_t lastUsed = 0;
    int64_t retryAt = 0;
    bool pending = false;
  };
  std::array<Entry, 4> entries_;
  std::mutex mutex_;
  std::atomic<uint32_t> revision_{0};
};

}
