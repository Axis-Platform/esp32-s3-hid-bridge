#include "../firmware/hid_bridge/protocol.h"

#include <assert.h>
#include <string.h>
#include <string>

using bridge::Action;
using bridge::Command;
using bridge::LineReader;
using bridge::ParseError;

static void check(const char *text, Action action, int first = 0, int second = 0) {
  char line[bridge::kMaxLine + 1];
  strcpy(line, text);
  Command parsed{};
  assert(bridge::parse(line, parsed) == ParseError::None);
  assert(parsed.action == action && parsed.first == first && parsed.second == second);
}

static void reject(const char *text, ParseError error) {
  char line[bridge::kMaxLine + 1];
  strcpy(line, text);
  Command parsed{};
  assert(bridge::parse(line, parsed) == error);
}

static LineReader::Result feed(LineReader &reader, const std::string &bytes) {
  auto result = LineReader::Result::Pending;
  for (auto byte : bytes) {
    result = reader.push(static_cast<uint8_t>(byte));
  }
  return result;
}

int main() {
  check("PING", Action::Ping);
  check("INFO", Action::Info);
  check("STATUS", Action::Status);
  check("MODE USB", Action::Usb);
  check("MODE BLE", Action::Ble);
  check("KEY A", Action::Key, 4);
  check("KEY 4", Action::Key, 33);
  check("KEY 0x04 0x02", Action::Key, 4, 2);
  check("KEY F12", Action::Key, 69);
  check("KEY F13", Action::Key, 104);
  check("KEY F24 255", Action::Key, 115, 255);
  check("KEY ENTER", Action::Key, 40);
  check("MOVE -127 +127", Action::Move, -127, 127);
  check("SCROLL 9", Action::Scroll, 9);
  check("SCROLL -1 0x0f", Action::Scroll, -1, 15);
  check("CLICK", Action::Click, 1);
  check("CLICK RIGHT", Action::Click, 2);
  check("CLICK MIDDLE", Action::Click, 4);
  check("RELEASE", Action::Release);

  reject("", ParseError::Command);
  reject("UNKNOWN", ParseError::Command);
  reject("MOVE 128 0", ParseError::Range);
  reject("SCROLL -128", ParseError::Range);
  reject("KEY A 256", ParseError::Range);
  reject("KEY F25", ParseError::Argument);
  reject("KEY 0xE0", ParseError::Argument);
  reject("KEY A 999999999999999999999999", ParseError::Argument);
  reject("MODE BLE USB", ParseError::Argument);
  reject("STATUS NOW", ParseError::Argument);
  reject("CLICK RIGHT 2", ParseError::Argument);
  reject("MOVE 1 2 3", ParseError::Argument);
  reject("MOVE 1", ParseError::Argument);
  reject("MOVE 0x 1", ParseError::Argument);

  LineReader reader;
  assert(feed(reader, "PI") == LineReader::Result::Pending);
  assert(feed(reader, "NG\r\n") == LineReader::Result::Complete);
  assert(strcmp(reader.line(), "PING") == 0);
  assert(feed(reader, std::string(bridge::kMaxLine, 'X') + "\n") == LineReader::Result::Complete);
  assert(feed(reader, std::string(bridge::kMaxLine + 1, 'X') + "\n") == LineReader::Result::Invalid);
  assert(feed(reader, "PI\rNG\n") == LineReader::Result::Invalid);
  assert(feed(reader, std::string("PING\0\n", 6)) == LineReader::Result::Invalid);
  assert(feed(reader, "STATUS\n") == LineReader::Result::Complete);
  assert(strcmp(reader.line(), "STATUS") == 0);
}
