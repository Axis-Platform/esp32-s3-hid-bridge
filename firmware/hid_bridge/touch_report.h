#pragma once

#include <array>
#include <stdint.h>

namespace bridge {

constexpr uint8_t kMaxTouchContacts = 2;

constexpr std::array<uint8_t, 13> touchReport(
    uint16_t x1, uint16_t y1, bool pressed, uint16_t x2 = 0, uint16_t y2 = 0,
    bool twoContacts = false) {
  return {
    static_cast<uint8_t>(pressed), 1,
    static_cast<uint8_t>(x1), static_cast<uint8_t>(x1 >> 8),
    static_cast<uint8_t>(y1), static_cast<uint8_t>(y1 >> 8),
    static_cast<uint8_t>(pressed && twoContacts), static_cast<uint8_t>(twoContacts ? 2 : 0),
    static_cast<uint8_t>(x2), static_cast<uint8_t>(x2 >> 8),
    static_cast<uint8_t>(y2), static_cast<uint8_t>(y2 >> 8),
    // 抬起帧保留触点 ID，由 Tip Switch 指示释放。
    static_cast<uint8_t>(twoContacts ? 2 : 1)
  };
}

}  // namespace bridge
