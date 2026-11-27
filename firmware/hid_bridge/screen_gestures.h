#pragma once

#include "protocol.h"

namespace bridge {

using PositionReport = bool (*)(int x, int y);
using ButtonReport = bool (*)(bool pressed);
using WaitMs = void (*)(unsigned durationMs);
using ClockMs = uint32_t (*)();

class ScreenGestures {
 public:
  ScreenGestures(PositionReport position, ButtonReport button, WaitMs wait, ClockMs clock, unsigned tapMs)
      : position_(position), button_(button), wait_(wait), clock_(clock), tapMs_(tapMs) {}

  bool execute(const Command &command);
  bool release();

 private:
  bool tap(unsigned durationMs);
  bool moveHeld(const Command &command, int travelMs);
  bool press();

  PositionReport position_;
  ButtonReport button_;
  WaitMs wait_;
  ClockMs clock_;
  unsigned tapMs_;
  bool pendingRelease_ = false;
};

}  // namespace bridge
