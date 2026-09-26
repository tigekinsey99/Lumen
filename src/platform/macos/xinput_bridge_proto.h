/**
 * @file src/platform/macos/xinput_bridge_proto.h
 * @brief Wire format and button/axis conversion for the Lumen XInput bridge.
 *
 * The XInput bridge sends controller state over localhost UDP to a replacement
 * xinput DLL running inside Wine (see tools/xinput-bridge). This header is
 * dependency-free so it can be unit tested and shared with the DLL.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace platf::xinput_bridge {
  constexpr std::uint16_t DEFAULT_PORT = 47600;
  constexpr int MAX_SLOTS = 4;
  constexpr std::size_t PACKET_SIZE = 28;

  /**
   * Subscribe packet, sent by each DLL instance (from its own ephemeral
   * 127.0.0.1 port) to Lumen's listening port every ~1 s:
   *   magic "LXS1" | version u8 | reserved[3]   (8 bytes, longer is accepted)
   * Lumen pushes LXI1 state packets to every subscriber refreshed within
   * SUBSCRIBER_TIMEOUT_MS.
   */
  constexpr std::size_t SUBSCRIBE_SIZE = 8;
  constexpr std::uint8_t SUBSCRIBE_VERSION = 1;
  constexpr int MAX_SUBSCRIBERS = 16;
  constexpr int SUBSCRIBER_TIMEOUT_MS = 5000;

  // XInput wButtons bits (XINPUT_GAMEPAD_*), plus the undocumented Guide bit
  // reported by XInputGetStateEx.
  constexpr std::uint16_t XI_DPAD_UP = 0x0001;
  constexpr std::uint16_t XI_DPAD_DOWN = 0x0002;
  constexpr std::uint16_t XI_DPAD_LEFT = 0x0004;
  constexpr std::uint16_t XI_DPAD_RIGHT = 0x0008;
  constexpr std::uint16_t XI_START = 0x0010;
  constexpr std::uint16_t XI_BACK = 0x0020;
  constexpr std::uint16_t XI_LEFT_THUMB = 0x0040;
  constexpr std::uint16_t XI_RIGHT_THUMB = 0x0080;
  constexpr std::uint16_t XI_LEFT_SHOULDER = 0x0100;
  constexpr std::uint16_t XI_RIGHT_SHOULDER = 0x0200;
  constexpr std::uint16_t XI_GUIDE = 0x0400;
  constexpr std::uint16_t XI_A = 0x1000;
  constexpr std::uint16_t XI_B = 0x2000;
  constexpr std::uint16_t XI_X = 0x4000;
  constexpr std::uint16_t XI_Y = 0x8000;

  /**
   * @brief Convert Sunshine/Moonlight buttonFlags (buttonFlags | buttonFlags2 << 16)
   *        to an XInput wButtons mask.
   *
   * The low 16 bits of Moonlight's flags are defined to match XInput exactly
   * (HOME 0x0400 == XInput Guide, 0x0800 unused in both). The extended bits
   * (PADDLE1-4 0x010000-0x080000, TOUCHPAD 0x100000, MISC 0x200000) have no
   * XInput equivalent on an Xbox 360 pad and are dropped, matching Sunshine's
   * Windows x360 (ViGEm) backend.
   */
  constexpr std::uint16_t buttons_from_sunshine(std::uint32_t flags) {
    constexpr std::uint16_t mask = XI_DPAD_UP | XI_DPAD_DOWN | XI_DPAD_LEFT | XI_DPAD_RIGHT |
                                   XI_START | XI_BACK | XI_LEFT_THUMB | XI_RIGHT_THUMB |
                                   XI_LEFT_SHOULDER | XI_RIGHT_SHOULDER | XI_GUIDE |
                                   XI_A | XI_B | XI_X | XI_Y;
    return static_cast<std::uint16_t>(flags & mask);
  }

  struct state_t {
    std::uint16_t buttons;  ///< XInput wButtons (incl. Guide)
    std::uint8_t lt, rt;
    std::int16_t lx, ly, rx, ry;  ///< XInput convention: +Y is up
  };

  /**
   * @brief Build a bridge state from Sunshine gamepad values.
   *
   * Moonlight already sends sticks in XInput convention (+Y up) and Sunshine's
   * Windows backend passes them straight through to ViGEm, so no sign flip.
   */
  constexpr state_t state_from_sunshine(std::uint32_t flags, std::uint8_t lt, std::uint8_t rt, std::int16_t lsX, std::int16_t lsY, std::int16_t rsX, std::int16_t rsY) {
    return state_t {buttons_from_sunshine(flags), lt, rt, lsX, lsY, rsX, rsY};
  }

  inline void put_u16(std::uint8_t *p, std::uint16_t v) {
    p[0] = static_cast<std::uint8_t>(v & 0xFF);
    p[1] = static_cast<std::uint8_t>(v >> 8);
  }

  inline void put_u32(std::uint8_t *p, std::uint32_t v) {
    for (int i = 0; i < 4; i++) {
      p[i] = static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF);
    }
  }

  /**
   * @brief Encode one packet (little-endian, 28 bytes):
   *   magic "LXI1" | index u8 | connected u8 | buttons u16 | lt u8 | rt u8 |
   *   lx ly rx ry i16 | seq u32 | reserved[6]
   */
  inline void encode(std::uint8_t out[PACKET_SIZE], std::uint8_t index, bool connected, const state_t &s, std::uint32_t seq) {
    std::memset(out, 0, PACKET_SIZE);
    std::memcpy(out, "LXI1", 4);
    out[4] = index;
    out[5] = connected ? 1 : 0;
    put_u16(out + 6, s.buttons);
    out[8] = s.lt;
    out[9] = s.rt;
    put_u16(out + 10, static_cast<std::uint16_t>(s.lx));
    put_u16(out + 12, static_cast<std::uint16_t>(s.ly));
    put_u16(out + 14, static_cast<std::uint16_t>(s.rx));
    put_u16(out + 16, static_cast<std::uint16_t>(s.ry));
    put_u32(out + 18, seq);
  }
  inline void encode_subscribe(std::uint8_t out[SUBSCRIBE_SIZE]) {
    std::memset(out, 0, SUBSCRIBE_SIZE);
    std::memcpy(out, "LXS1", 4);
    out[4] = SUBSCRIBE_VERSION;
  }

  /** @return true if buf is a valid subscribe packet (any version >= 1). */
  inline bool is_subscribe(const std::uint8_t *buf, std::size_t len) {
    return len >= SUBSCRIBE_SIZE && std::memcmp(buf, "LXS1", 4) == 0 && buf[4] >= 1;
  }
}  // namespace platf::xinput_bridge
