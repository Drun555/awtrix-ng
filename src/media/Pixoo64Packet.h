#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "platform/esp32/Pixoo64Board.h"
#include "core/render/Color.h"

namespace awtrix::pixoo64 {

// Pixoo LED-board protocol documented in acidmiku/pixoo64-wled, PIXOO64.md.
inline constexpr std::size_t kChunkBytes = 240;
inline constexpr std::size_t kHeaderBytes = 4;
inline constexpr std::size_t kOverhead = kHeaderBytes + 1;
inline constexpr std::size_t kRgbBytes = kPanelSide * kPanelSide * 3;
inline constexpr std::size_t kFrameBytes = kOverhead + kRgbBytes + kChunkBytes;

inline void writeEnvelope(uint8_t* out, uint8_t command, std::size_t payloadBytes) {
  out[0] = 0xAA;
  out[1] = static_cast<uint8_t>(payloadBytes);
  out[2] = static_cast<uint8_t>(payloadBytes >> 8);
  out[3] = command;
  out[kHeaderBytes + payloadBytes] = 0xBB;
}

// Commands share their 240-byte transfer with a padding packet. A full frame
// instead has an entire extra 240-byte padding packet under the same CS.
template <std::size_t N>
inline void packCommand(uint8_t (&out)[kChunkBytes], uint8_t cmd, const uint8_t (&payload)[N]) {
  static_assert(N + 2 * kOverhead <= kChunkBytes);
  std::memset(out, 0, sizeof(out));
  writeEnvelope(out, cmd, N);
  std::memcpy(out + kHeaderBytes, payload, N);
  writeEnvelope(out + kOverhead + N, 0x21, kChunkBytes - 2 * kOverhead - N);
}

struct FramePacket {
  // Arduino SPI reads whole words from its input, including at the unaligned end.
  alignas(uint32_t) uint8_t bytes[(kFrameBytes + 3) & ~std::size_t(3)]{};

  FramePacket() {
    writeEnvelope(bytes, 0x00, kRgbBytes);
    writeEnvelope(bytes + kOverhead + kRgbBytes, 0x21, kChunkBytes - kOverhead);
  }

  void setPixel(int x, int y, uint32_t rgb) {
    uint8_t* pixel = bytes + kHeaderBytes + 3 * (y * kPanelSide + x);
    pixel[0] = color::red(rgb);
    pixel[1] = color::green(rgb);
    pixel[2] = color::blue(rgb);
  }
};

inline constexpr uint8_t brightnessPercent(uint8_t brightness) {
  return static_cast<uint8_t>((brightness * 100u + 127u) / 255u);
}

}
