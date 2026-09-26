/**
 * @file tests/unit/platform/test_xinput_bridge.cpp
 * @brief Test the XInput bridge packet encoder and button conversion.
 */
#include "../../tests_common.h"

#include <src/platform/common.h>
#include <src/platform/macos/xinput_bridge_proto.h>

using namespace platf::xinput_bridge;

TEST(XInputBridgeTest, LowButtonsPassThroughUnchanged) {
  // Moonlight's low 16 flag bits are XInput-compatible, incl. HOME == Guide
  EXPECT_EQ(buttons_from_sunshine(platf::A), XI_A);
  EXPECT_EQ(buttons_from_sunshine(platf::B), XI_B);
  EXPECT_EQ(buttons_from_sunshine(platf::X), XI_X);
  EXPECT_EQ(buttons_from_sunshine(platf::Y), XI_Y);
  EXPECT_EQ(buttons_from_sunshine(platf::DPAD_UP | platf::DPAD_DOWN | platf::DPAD_LEFT | platf::DPAD_RIGHT), 0x000F);
  EXPECT_EQ(buttons_from_sunshine(platf::START), XI_START);
  EXPECT_EQ(buttons_from_sunshine(platf::BACK), XI_BACK);
  EXPECT_EQ(buttons_from_sunshine(platf::LEFT_STICK), XI_LEFT_THUMB);
  EXPECT_EQ(buttons_from_sunshine(platf::RIGHT_STICK), XI_RIGHT_THUMB);
  EXPECT_EQ(buttons_from_sunshine(platf::LEFT_BUTTON), XI_LEFT_SHOULDER);
  EXPECT_EQ(buttons_from_sunshine(platf::RIGHT_BUTTON), XI_RIGHT_SHOULDER);
  EXPECT_EQ(buttons_from_sunshine(platf::HOME), XI_GUIDE);
}

TEST(XInputBridgeTest, ExtendedButtonsDropped) {
  std::uint32_t ext = platf::PADDLE1 | platf::PADDLE2 | platf::PADDLE3 | platf::PADDLE4 |
                      platf::TOUCHPAD_BUTTON | platf::MISC_BUTTON | 0x0800;
  EXPECT_EQ(buttons_from_sunshine(ext), 0);
  EXPECT_EQ(buttons_from_sunshine(ext | platf::A), XI_A);
}

TEST(XInputBridgeTest, EncodeLayout) {
  auto s = state_from_sunshine(platf::A | platf::HOME | platf::PADDLE1, 10, 255, -32768, 32767, 1234, -1);
  std::uint8_t b[PACKET_SIZE];
  encode(b, 2, true, s, 0x01020304);

  EXPECT_EQ(std::memcmp(b, "LXI1", 4), 0);
  EXPECT_EQ(b[4], 2);
  EXPECT_EQ(b[5], 1);
  EXPECT_EQ(b[6] | (b[7] << 8), 0x1400);  // A | Guide, paddle dropped
  EXPECT_EQ(b[8], 10);
  EXPECT_EQ(b[9], 255);
  EXPECT_EQ((std::int16_t) (b[10] | (b[11] << 8)), -32768);
  EXPECT_EQ((std::int16_t) (b[12] | (b[13] << 8)), 32767);  // +Y up, no flip
  EXPECT_EQ((std::int16_t) (b[14] | (b[15] << 8)), 1234);
  EXPECT_EQ((std::int16_t) (b[16] | (b[17] << 8)), -1);
  EXPECT_EQ(b[18], 0x04);
  EXPECT_EQ(b[21], 0x01);
  for (int i = 22; i < 28; i++) {
    EXPECT_EQ(b[i], 0);
  }
}

TEST(XInputBridgeTest, SubscribePacket) {
  std::uint8_t b[SUBSCRIBE_SIZE];
  encode_subscribe(b);
  EXPECT_EQ(std::memcmp(b, "LXS1", 4), 0);
  EXPECT_EQ(b[4], SUBSCRIBE_VERSION);
  EXPECT_TRUE(is_subscribe(b, sizeof(b)));

  // Longer packets are accepted (forward compatible)
  std::uint8_t longer[16] {};
  std::memcpy(longer, b, sizeof(b));
  EXPECT_TRUE(is_subscribe(longer, sizeof(longer)));

  // Too short, bad magic, version 0, or a state packet are rejected
  EXPECT_FALSE(is_subscribe(b, 7));
  std::uint8_t bad[SUBSCRIBE_SIZE];
  std::memcpy(bad, b, sizeof(b));
  bad[3] = '2';
  EXPECT_FALSE(is_subscribe(bad, sizeof(bad)));
  std::memcpy(bad, b, sizeof(b));
  bad[4] = 0;
  EXPECT_FALSE(is_subscribe(bad, sizeof(bad)));
  std::uint8_t state[PACKET_SIZE];
  encode(state, 0, true, state_t {}, 1);
  EXPECT_FALSE(is_subscribe(state, sizeof(state)));
}
