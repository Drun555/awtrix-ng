#include "../support.h"

#include "media/pictures/PictureDecoder.h"
#include "platform/esp32/images/PixooPictures.h"
#include "png_fixtures.h"
#include "remote_image_fixtures.h"

using namespace awtrix;
using images::DecodeFailure;
using media::RemoteImage;
using media::RemoteState;

namespace {
class Pictures : public images::PixooPictures {
 public:
  using PixooPictures::publish;
  int requests = 0;
  std::string last;
  bool queuePicture(int, std::string url) override {
    ++requests;
    last = std::move(url);
    return true;
  }
};
}

int main() {
  constexpr auto check = awtrix::test::require;
  Pictures source;
  RemoteImage image;
  constexpr auto url = "https://example.org/image.jpg?sig=test#v1";
  const auto before = source.generation();
  check(source.get(url, 64, 64, image) == RemoteState::kPending &&
        source.get(url, 64, 64, image) == RemoteState::kPending && source.requests == 1,
        "successive frames share one request");
  check(source.last == "https://example.org/image.jpg?sig=test",
        "send the signed query but strip the local cache key");
  check(images::decodePicture(kLargeQuadrantsJpeg, sizeof(kLargeQuadrantsJpeg), 64, 64, image) ==
        DecodeFailure::None, "scale baseline JPEG with the device decoder");
  source.publish(0, std::move(image));
  check(before != source.generation() && source.get(url, 64, 64, image) == RemoteState::kReady &&
        image.width == 64 && image.height == 64 && image.pixels.size() == 4096 &&
        (image.pixels[8 * 64 + 8] >> 16) > 200 && (image.pixels[56 * 64 + 8] & 255) > 200,
        "completed JPEG is upright and fitted");
  image.pixels.clear();
  check(source.get(url, 64, 64, image) == RemoteState::kReady && source.requests == 1,
        "a new rotation reuses the cached image");
  check(source.get("http://example.org/a", 64, 64, image) == RemoteState::kPending,
        "a different URL starts a new request");
  source.publish(1, {});
  check(source.get("http://example.org/a", 64, 64, image) == RemoteState::kFailed &&
        source.requests == 2, "a failed response backs off");
  Pictures busy;
  for (int i = 0; i < 5; ++i)
    busy.get("https://example.org/a#" + std::to_string(i), 64, 64, image);
  check(busy.requests == 4, "pending slots stay pinned while all four downloads are queued");
  busy.publish(2, {});
  busy.get("https://example.org/a#4", 64, 64, image);
  check(busy.requests == 5 && busy.last == "https://example.org/a",
        "a new cache key reuses the first settled slot");
  check(images::decodePicture(kQuadrantsPng, sizeof(kQuadrantsPng), 64, 64, image) ==
        DecodeFailure::None && image.pixels[0] == 0xff0000, "fit PNG to the panel");
  check(images::decodePicture(kQuadrantsJpeg, 100, 64, 64, image) == DecodeFailure::Format &&
        image.bytes() == 0, "a broken image leaves no partial frame");
  check(images::decodePicture(kProgressiveJpeg, sizeof(kProgressiveJpeg), 64, 64, image) ==
        DecodeFailure::Format, "unsupported JPEG fails cleanly");
}
