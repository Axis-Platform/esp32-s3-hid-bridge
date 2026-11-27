#pragma once

#include <stddef.h>
#include <stdint.h>

namespace bridge {

constexpr size_t kMaxLine = 63;

enum class Action { Ping, Info, Status, Usb, Ble, Key, Move, Scroll, Click, Release };
enum class ParseError { None, Command, Argument, Range };

struct Command {
  Action action{};
  int first = 0;
  int second = 0;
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
