#include <unity.h>

#include "media/Pixoo64Packet.h"

using namespace awtrix::pixoo64;

void setUp() {}
void tearDown() {}

static void test_frame_reaches_last_pixel_before_padding() {
  FramePacket frame;
  frame.setPixel(0, 0, 0xFFEEDD);
  frame.setPixel(63, 63, 0x123456);
  const uint8_t head[] = {0xAA, 0, 0x30, 0, 0xFF, 0xEE, 0xDD};
  const uint8_t tail[] = {0x12, 0x34, 0x56, 0xBB, 0xAA, 0xEB, 0, 0x21};
  TEST_ASSERT_EQUAL_UINT32(12533u, kFrameBytes);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(head, frame.bytes, sizeof(head));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(tail, frame.bytes + 12289, sizeof(tail));
  TEST_ASSERT_EACH_EQUAL_UINT8(0, frame.bytes + 12297, 235);
  TEST_ASSERT_EQUAL_HEX8(0xBB, frame.bytes[12532]);
}

static void test_control_packets_fill_one_chunk_including_padding() {
  uint8_t out[kChunkBytes];
  const uint8_t current[] = {75, 75, 75};
  packCommand(out, 0x22, current);
  const uint8_t setup[] = {0xAA, 3, 0, 0x22, 75, 75, 75, 0xBB, 0xAA, 227, 0, 0x21};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(setup, out, sizeof(setup));
  TEST_ASSERT_EACH_EQUAL_UINT8(0, out + sizeof(setup), 227);
  TEST_ASSERT_EQUAL_HEX8(0xBB, out[239]);

  const uint8_t percent[] = {brightnessPercent(128)};
  packCommand(out, 0x01, percent);
  const uint8_t light[] = {0xAA, 1, 0, 0x01, 50, 0xBB, 0xAA, 229, 0, 0x21};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(light, out, sizeof(light));
  TEST_ASSERT_EACH_EQUAL_UINT8(0, out + sizeof(light), 229);
  TEST_ASSERT_EQUAL_HEX8(0xBB, out[239]);
  TEST_ASSERT_EQUAL_UINT8(0, brightnessPercent(0));
  TEST_ASSERT_EQUAL_UINT8(100, brightnessPercent(255));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_frame_reaches_last_pixel_before_padding);
  RUN_TEST(test_control_packets_fill_one_chunk_including_padding);
  return UNITY_END();
}
