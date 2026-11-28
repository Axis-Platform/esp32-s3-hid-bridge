#pragma once

#include "protocol.h"

namespace bridge {

using PositionReport = bool (*)(int x, int y);
using ButtonReport = bool (*)(bool pressed);
using WaitMs = void (*)(unsigned durationMs);
using ClockMs = uint32_t (*)();
using TwoContactReport = bool (*)(int x1, int y1, int x2, int y2, bool pressed);

using SingleContactReport = bool (*)(int x, int y, bool pressed);

class StreamTouch {
 public:
  StreamTouch(SingleContactReport report, ClockMs clock) : report_(report), clock_(clock) {}
  bool execute(const Command &command);
  bool release();
  void expire();

 private:
  SingleContactReport report_;
  ClockMs clock_;
  int x_ = 0;
  int y_ = 0;
  bool pressed_ = false;
  bool releasing_ = false;
  uint32_t lastActivity_ = 0;
  uint32_t releasedAt_ = 0;
};

class PinchGesture {
 public:
  PinchGesture(TwoContactReport report, WaitMs wait, ClockMs clock)
      : report_(report), wait_(wait), clock_(clock) {}
  bool execute(const Command &command);
  bool release();

 private:
  TwoContactReport report_;
  WaitMs wait_;
  ClockMs clock_;
  int x1_ = 0;
  int y1_ = 0;
  int x2_ = 0;
  int y2_ = 0;
  bool pendingRelease_ = false;
};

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
