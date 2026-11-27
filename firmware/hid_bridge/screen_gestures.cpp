#include "screen_gestures.h"

namespace bridge {

bool ScreenGestures::press() {
  // 发送失败时，目标仍可能已经处理了按下报告。
  pendingRelease_ = true;
  return button_(true);
}

bool ScreenGestures::release() {
  if (!pendingRelease_) {
    return true;
  }
  for (int attempt = 0; attempt < 3; ++attempt) {
    if (button_(false)) {
      pendingRelease_ = false;
      return true;
    }
    if (attempt < 2) {
      wait_(15);
    }
  }
  return false;
}

bool ScreenGestures::tap(unsigned durationMs) {
  const bool pressed = press();
  if (pressed) {
    wait_(durationMs);
  }
  const bool released = release();
  return pressed && released;
}

bool ScreenGestures::moveHeld(const Command &command, int travelMs) {
  constexpr int intervalMs = 16;
  const int steps = (travelMs + intervalMs - 1) / intervalMs;
  const uint32_t start = clock_();
  for (int step = 1; step <= steps; ++step) {
    const auto deadline = static_cast<uint32_t>(travelMs * step / steps);
    uint32_t elapsed = clock_() - start;
    if (elapsed < deadline) {
      wait_(deadline - elapsed);
      elapsed = clock_() - start;
    }
    // 丢弃已经错过的中间采样，保留终点。
    const int reached = elapsed >= static_cast<uint32_t>(travelMs) ? steps : elapsed * steps / travelMs;
    if (reached > step) {
      step = reached;
    }
    const int x = command.first + (command.endX - command.first) * step / steps;
    const int y = command.second + (command.endY - command.second) * step / steps;
    if (!position_(x, y)) {
      return false;
    }
  }
  return true;
}

bool ScreenGestures::execute(const Command &command) {
  if (!release() || !position_(command.first, command.second)) {
    return false;
  }
  switch (command.action) {
    case Action::Point:
      return true;
    case Action::Tap:
      return tap(tapMs_);
    case Action::DoubleTap:
      if (!tap(tapMs_)) {
        return false;
      }
      wait_(80);
      return tap(tapMs_);
    case Action::LongPress:
      return tap(command.durationMs);
    case Action::Swipe:
    case Action::Drag: {
      bool delivered = press();
      const int hold = command.action == Action::Drag ? kDragHoldMs : 0;
      if (delivered) {
        if (hold) {
          wait_(hold);
        }
        delivered = moveHeld(command, command.durationMs - hold);
      }
      const bool released = release();
      return delivered && released;
    }
    default:
      return false;
  }
}

}  // namespace bridge
