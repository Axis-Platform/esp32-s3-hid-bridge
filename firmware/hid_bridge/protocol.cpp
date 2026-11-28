#include "protocol.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

namespace bridge {
namespace {

bool number(const char *token, long &value) {
  if (!token || !*token) {
    return false;
  }
  const char *digits = (*token == '+' || *token == '-') ? token + 1 : token;
  const int base = strncmp(digits, "0x", 2) == 0 || strncmp(digits, "0X", 2) == 0 ? 16 : 10;
  char *end;
  errno = 0;
  value = strtol(token, &end, base);
  return end != token && *end == '\0' && errno != ERANGE;
}

int keyUsage(const char *key) {
  if (!key) {
    return 0;
  }
  if (key[1] == '\0') {
    if (*key >= 'A' && *key <= 'Z') {
      return 4 + *key - 'A';
    }
    if (*key >= '1' && *key <= '9') {
      return 30 + *key - '1';
    }
    if (*key == '0') {
      return 39;
    }
  }

  static constexpr struct {
    const char *name;
    int usage;
  } namedKeys[] = {
      {"ENTER", 40}, {"ESC", 41}, {"BACKSPACE", 42}, {"TAB", 43}, {"SPACE", 44},
      {"HOME", 74}, {"PAGEUP", 75}, {"DELETE", 76}, {"END", 77}, {"PAGEDOWN", 78},
      {"RIGHT", 79}, {"LEFT", 80}, {"DOWN", 81}, {"UP", 82},
  };
  for (const auto &named : namedKeys) {
    if (strcmp(key, named.name) == 0) {
      return named.usage;
    }
  }

  long value;
  if (*key == 'F' && number(key + 1, value) && value >= 1 && value <= 24) {
    return value <= 12 ? 57 + value : 91 + value;
  }
  if (number(key, value) && value >= 4 && value <= 0xA4) {
    return value;
  }
  return 0;
}

uint16_t androidUsage(const char *name) {
  if (!name) {
    return 0;
  }
  static constexpr struct {
    const char *name;
    uint16_t usage;
  } keys[] = {
      {"HOME", 0x0223},
      {"BACK", 0x0224},
      {"RECENTS", 0x029F},
      {"ALL_APPS", 0x01A2},
      {"VOLUME_UP", 0x00E9},
      {"VOLUME_DOWN", 0x00EA},
      {"VOLUME_MUTE", 0x00E2},
  };
  for (const auto &key : keys) {
    if (strcmp(name, key.name) == 0) {
      return key.usage;
    }
  }
  return 0;
}

ParseError delta(const char *x, const char *y, bool optionalY, Command &command) {
  long first, second = 0;
  if (!number(x, first) || ((!optionalY || y) && !number(y, second))) {
    return ParseError::Argument;
  }
  if (first < -127 || first > 127 || second < -127 || second > 127) {
    return ParseError::Range;
  }
  command.first = first;
  command.second = second;
  return ParseError::None;
}

ParseError screen(const char *verb, char *next, Command &command) {
  static constexpr struct {
    const char *name;
    Action action;
    int coordinates;
    int defaultDurationMs;
  } gestures[] = {
      {"POINT", Action::Point, 2, 0},
      {"TAP", Action::Tap, 2, 0},
      {"DOUBLE_TAP", Action::DoubleTap, 2, 0},
      {"LONG_PRESS", Action::LongPress, 2, 1000},
      {"SWIPE", Action::Swipe, 4, 500},
      {"DRAG", Action::Drag, 4, 1000},
      {"PINCH", Action::Pinch, 8, 500},
      {"TOUCH_DOWN", Action::TouchDown, 2, 0},
      {"TOUCH_MOVE", Action::TouchMove, 2, 0},
      {"TOUCH_UP", Action::TouchUp, 2, 0},
  };
  for (const auto &gesture : gestures) {
    if (strcmp(verb, gesture.name) != 0) {
      continue;
    }
    command.action = gesture.action;
    int *const fields[] = {
        &command.first, &command.second, &command.endX, &command.endY,
        &command.secondStartX, &command.secondStartY, &command.secondEndX, &command.secondEndY,
    };
    for (int i = 0; i < gesture.coordinates; ++i) {
      long value;
      if (!number(strtok_r(nullptr, " ", &next), value)) {
        return ParseError::Argument;
      }
      if (value < 0 || value > kMaxCoordinate) {
        return ParseError::Range;
      }
      *fields[i] = value;
    }
    const char *durationToken = strtok_r(nullptr, " ", &next);
    long durationMs = gesture.defaultDurationMs;
    if ((durationToken && (!durationMs || !number(durationToken, durationMs))) || strtok_r(nullptr, " ", &next)) {
      return ParseError::Argument;
    }
    const int minimum = gesture.action == Action::Drag ? kDragHoldMs + 1 : 1;
    if (gesture.defaultDurationMs && (durationMs < minimum || durationMs > kMaxDurationMs)) {
      return ParseError::Range;
    }
    if (gesture.action == Action::Pinch &&
        ((command.first == command.secondStartX && command.second == command.secondStartY) ||
         (command.endX == command.secondEndX && command.endY == command.secondEndY))) {
      return ParseError::Range;
    }
    command.durationMs = durationMs;
    return ParseError::None;
  }
  return ParseError::Command;
}

}  // namespace

ParseError parse(char *line, Command &command) {
  command = {};
  char *next = nullptr;
  const char *verb = strtok_r(line, " ", &next);
  if (!verb) {
    return ParseError::Command;
  }
  const auto screenResult = screen(verb, next, command);
  if (screenResult != ParseError::Command) {
    return screenResult;
  }
  const char *first = strtok_r(nullptr, " ", &next);
  const char *second = strtok_r(nullptr, " ", &next);
  if (strtok_r(nullptr, " ", &next)) {
    return ParseError::Argument;
  }

  static constexpr struct {
    const char *verb;
    Action action;
  } simpleCommands[] = {
      {"PING", Action::Ping}, {"INFO", Action::Info}, {"STATUS", Action::Status}, {"RELEASE", Action::Release},
      {"SCREEN_STATUS", Action::ScreenStatus}, {"TOUCH_STREAM", Action::TouchStream}, {"ANDROID_STATUS", Action::AndroidStatus},
  };
  for (const auto &simple : simpleCommands) {
    if (strcmp(verb, simple.verb) == 0) {
      command.action = simple.action;
      return first ? ParseError::Argument : ParseError::None;
    }
  }
  if (strcmp(verb, "ANDROID") == 0) {
    command.action = Action::AndroidKey;
    command.first = androidUsage(first);
    return command.first && !second ? ParseError::None : ParseError::Argument;
  }
  if (strcmp(verb, "MODE") == 0) {
    static constexpr struct {
      const char *name;
      Action action;
    } modes[] = {{"USB", Action::Usb}, {"BLE", Action::Ble}, {"BLE_TOUCH", Action::BleTouch}};
    if (first && !second) {
      for (const auto &mode : modes) {
        if (strcmp(first, mode.name) == 0) {
          command.action = mode.action;
          return ParseError::None;
        }
      }
    }
    return ParseError::Argument;
  }
  if (strcmp(verb, "MOVE") == 0 || strcmp(verb, "SCROLL") == 0) {
    const bool scroll = strcmp(verb, "SCROLL") == 0;
    command.action = scroll ? Action::Scroll : Action::Move;
    return delta(first, second, scroll, command);
  }
  if (strcmp(verb, "CLICK") == 0) {
    command.action = Action::Click;
    if (second) {
      return ParseError::Argument;
    }
    if (!first || strcmp(first, "LEFT") == 0) {
      command.first = 1;
    } else if (strcmp(first, "RIGHT") == 0) {
      command.first = 2;
    } else if (strcmp(first, "MIDDLE") == 0) {
      command.first = 4;
    } else {
      return ParseError::Argument;
    }
    return ParseError::None;
  }
  if (strcmp(verb, "KEY") == 0) {
    command.action = Action::Key;
    command.first = keyUsage(first);
    long modifiers = 0;
    if (!command.first || (second && !number(second, modifiers))) {
      return ParseError::Argument;
    }
    if (modifiers < 0 || modifiers > 255) {
      return ParseError::Range;
    }
    command.second = modifiers;
    return ParseError::None;
  }
  return ParseError::Command;
}

LineReader::Result LineReader::push(uint8_t byte) {
  if (byte == '\n') {
    line_[length_] = '\0';
    const auto result = invalid_ ? Result::Invalid : Result::Complete;
    length_ = 0;
    invalid_ = false;
    carriageReturn_ = false;
    return result;
  }
  if (byte == '\r' && !carriageReturn_) {
    carriageReturn_ = true;
  } else if (carriageReturn_ || length_ == kMaxLine || byte < 32 || byte > 126) {
    invalid_ = true;
  } else if (!invalid_) {
    line_[length_++] = static_cast<char>(byte);
  }
  return Result::Pending;
}

}  // namespace bridge
