#ifdef AWTRIX_BOARD_PIXOO64

#include "platform/esp32/images/PixooPictures.h"

#include "core/net/Url.h"
#include "media/JpegDecoder.h"
#include "media/pictures/PictureDecoder.h"
#include "media/pictures/PictureFit.h"

namespace awtrix::images {

media::RemoteState PixooPictures::get(std::string_view url, int width, int height, media::RemoteImage& out) {
  using media::RemoteState;
  if (width != kSide || height != kSide) return RemoteState::kFailed;
  const auto now = monotonicMs();
  std::lock_guard<std::mutex> lock(mutex_);
  Entry* slot = nullptr;
  for (auto& e : entries_) {
    if (e.url == url) {
      e.lastUsed = now;
      if (e.pending) return RemoteState::kPending;
      if (e.image.bytes()) return out.copyFrom(e.image) ? RemoteState::kReady : RemoteState::kFailed;
      if (now < e.retryAt) return RemoteState::kFailed;
      slot = &e;
      break;
    }
    if (!e.pending && (!slot || e.lastUsed < slot->lastUsed)) slot = &e;
  }
  if (!slot) return RemoteState::kPending;
  const auto parsed = net::parseUrl(url);
  if (!parsed || parsed->userinfo) return RemoteState::kFailed;
  // Use the fragment in the cache key only. HTTP requests omit it.
  if (!queuePicture(slot - entries_.data(), parsed->origin() + parsed->requestTarget()))
    return RemoteState::kFailed;
  slot->url.assign(url.data(), url.size());
  slot->image = {};
  slot->lastUsed = now;
  slot->pending = true;
  return RemoteState::kPending;
}

void PixooPictures::publish(int slot, media::RemoteImage image) {
  std::lock_guard<std::mutex> lock(mutex_);
  auto& e = entries_[slot];
  e.pending = false;
  e.retryAt = monotonicMs() + 30000;
  e.image = std::move(image);
  ++revision_;
}

// Decode MCUs straight into the fitter, never a full-resolution framebuffer.
DecodeFailure decodeJpeg(const uint8_t* data, std::size_t size, int width, int height,
                         media::RemoteImage& out) {
  media::JpegDecoder decoder;
  if (decoder.prepare(data, size) != JDR_OK) return DecodeFailure::Format;
  if (decoder.width() > 2048 || decoder.height() > 2048) return DecodeFailure::TooManyPixels;
  uint8_t scale = 0;
  while (scale < 3 && (decoder.width() >> (scale + 1)) >= width &&
         (decoder.height() >> (scale + 1)) >= height) ++scale;
  PictureFit fit;
  if (!fit.begin(decoder.width() >> scale, decoder.height() >> scale, width, height))
    return DecodeFailure::Memory;
  const auto pixel = [](void* target, int x, int y, uint32_t rgb) {
    static_cast<PictureFit*>(target)->add(x, y, rgb >> 16, rgb >> 8, rgb);
  };
  if (decoder.decode(pixel, &fit, scale) != JDR_OK) return DecodeFailure::Format;
  if (!fit.finish(out.pixels)) return DecodeFailure::Memory;
  out.width = width;
  out.height = height;
  return DecodeFailure::None;
}

}

#endif
