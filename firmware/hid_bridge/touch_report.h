#pragma once

#include <array>
#include <stdint.h>

namespace bridge {

constexpr std::array<uint8_t, 7> singleTouchReport(uint16_t x, uint16_t y, bool pressed) {
  return {
    static_cast<uint8_t>(pressed), 1,
    static_cast<uint8_t>(x), static_cast<uint8_t>(x >> 8),
    static_cast<uint8_t>(y), static_cast<uint8_t>(y >> 8),
    1  // 抬起报告也包含该触点，接触状态由 Tip Switch 指示。
  };
}

}  // namespace bridge
