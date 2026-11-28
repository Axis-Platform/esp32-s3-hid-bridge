#pragma once

#include <stddef.h>
#include <stdint.h>

namespace bridge {

constexpr size_t kMaxLine = 63;
constexpr int kMaxCoordinate = 32767;
constexpr int kMaxDurationMs = 5000;
constexpr int kDragHoldMs = 500;

enum class Action { Ping, Info, Status, Usb, Ble, BleTouch, Key, Move, Scroll, Click, Release, ScreenStatus, Point, Tap, DoubleTap, LongPress, Swipe, Drag, Pinch, TouchStream, TouchDown, TouchMove, TouchUp, AndroidStatus, AndroidKey };
enum class ParseError { None, Command, Argument, Range };

struct Command {
  Action action{};
  int first = 0;
  int second = 0;
  int endX = 0;
  int endY = 0;
  int durationMs = 0;
  int secondStartX = 0;
  int secondStartY = 0;
  int secondEndX = 0;
  int secondEndY = 0;
};

ParseError parse(char *line, Command &command);

class LineReader {
 public:
  enum class Result { Pending, Complete, Invalid };

  Result push(uint8_t byte);
  char *line() { return line_; }

 private:
  char line_[kMaxLine + 1]{};
  size_t length_ = 0;
  bool invalid_ = false;
  bool carriageReturn_ = false;
};

}  // namespace bridge
