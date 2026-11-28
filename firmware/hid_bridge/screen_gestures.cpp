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

namespace {

int interpolate(int start, int end, int step, int steps) {
  return start + (end - start) * step / steps;
}

template <typename SendFrame>
bool moveHeldFrames(int travelMs, WaitMs wait, ClockMs clock, SendFrame sendFrame) {
  constexpr int intervalMs = 16;
  const int steps = (travelMs + intervalMs - 1) / intervalMs;
  const uint32_t start = clock();
  for (int step = 1; step <= steps; ++step) {
    const auto deadline = static_cast<uint32_t>(travelMs * step / steps);
    uint32_t elapsed = clock() - start;
    if (elapsed < deadline) {
      wait(deadline - elapsed);
      elapsed = clock() - start;
    }
    // 丢弃已经错过的中间采样，保留终点。
    const int reached = elapsed >= static_cast<uint32_t>(travelMs) ? steps : elapsed * steps / travelMs;
    if (reached > step) {
      step = reached;
    }
    if (!sendFrame(step, steps)) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool ScreenGestures::moveHeld(const Command &command, int travelMs) {
  return moveHeldFrames(travelMs, wait_, clock_, [&](int step, int steps) {
    return position_(interpolate(command.first, command.endX, step, steps),
                     interpolate(command.second, command.endY, step, steps));
  });
}

bool StreamTouch::release() {
  if (!pressed_) {
    return true;
  }
  releasing_ = true;
  releasedAt_ = clock_();
  if (!report_(x_, y_, false)) {
    return false;
  }
  pressed_ = false;
  releasing_ = false;
  return true;
}

void StreamTouch::expire() {
  constexpr uint32_t leaseMs = 1500;
  constexpr uint32_t retryMs = 50;
  const auto now = clock_();
  if (pressed_ && (releasing_ ? now - releasedAt_ >= retryMs : now - lastActivity_ >= leaseMs)) {
    release();
  }
}

bool StreamTouch::execute(const Command &command) {
  expire();
  const bool down = command.action == Action::TouchDown;
  const bool up = command.action == Action::TouchUp;
  if (down) {
    if (!release()) {
      return false;
    }
  } else if (!pressed_ || releasing_) {
    return up && release();
  }

  const bool changed = x_ != command.first || y_ != command.second;
  x_ = command.first;
  y_ = command.second;
  lastActivity_ = clock_();
  pressed_ = true;
  const bool delivered = (!down && !changed) || report_(x_, y_, true);
  if (up || !delivered) {
    const bool released = release();
    return delivered && released;
  }
  return true;
}

bool PinchGesture::release() {
  for (int attempt = 0; pendingRelease_ && attempt < 3; ++attempt) {
    if (attempt) {
      wait_(15);
    }
    pendingRelease_ = !report_(x1_, y1_, x2_, y2_, false);
  }
  return !pendingRelease_;
}

bool PinchGesture::execute(const Command &command) {
  if (command.durationMs <= 0 || !release()) {
    return false;
  }
  x1_ = command.first;
  y1_ = command.second;
  x2_ = command.secondStartX;
  y2_ = command.secondStartY;
  // 发送超时也可能已被主机处理，必须尝试释放。
  pendingRelease_ = true;
  const bool delivered = report_(x1_, y1_, x2_, y2_, true) &&
      moveHeldFrames(command.durationMs, wait_, clock_, [&](int step, int steps) {
        x1_ = interpolate(command.first, command.endX, step, steps);
        y1_ = interpolate(command.second, command.endY, step, steps);
        x2_ = interpolate(command.secondStartX, command.secondEndX, step, steps);
        y2_ = interpolate(command.secondStartY, command.secondEndY, step, steps);
        return report_(x1_, y1_, x2_, y2_, true);
      });
  const bool released = release();
  return delivered && released;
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
