#include "../firmware/hid_bridge/protocol.h"
#include "../firmware/hid_bridge/touch_report.h"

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
  const std::array<uint8_t, 13> pressed{1, 1, 0x34, 0x12, 0xff, 0x7f, 0, 0, 0, 0, 0, 0, 1};
  const std::array<uint8_t, 13> both{1, 1, 0x34, 0x12, 0xff, 0x7f, 1, 2, 2, 0, 3, 0, 2};
  const std::array<uint8_t, 13> released{0, 1, 0x34, 0x12, 0xff, 0x7f, 0, 2, 2, 0, 3, 0, 2};
  assert(bridge::touchReport(0x1234, 32767, true) == pressed);
  assert(bridge::touchReport(0x1234, 32767, true, 2, 3, true) == both);
  assert(bridge::touchReport(0x1234, 32767, false, 2, 3, true) == released);
  check("PING", Action::Ping);
  check("INFO", Action::Info);
  check("STATUS", Action::Status);
  check("MODE USB", Action::Usb);
  check("MODE BLE", Action::Ble);
  check("MODE BLE_TOUCH", Action::BleTouch);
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
  check("SCREEN_STATUS", Action::ScreenStatus);
  check("TOUCH_STREAM", Action::TouchStream);
  check("TOUCH_DOWN 10 20", Action::TouchDown, 10, 20);
  check("TOUCH_MOVE 20 30", Action::TouchMove, 20, 30);
  check("TOUCH_UP 30 40", Action::TouchUp, 30, 40);
  reject("TOUCH_MOVE 32768 1", ParseError::Range);
  reject("TOUCH_UP 1 2 3", ParseError::Argument);
  check("ANDROID_STATUS", Action::AndroidStatus);
  check("ANDROID HOME", Action::AndroidKey, 0x0223);
  check("ANDROID BACK", Action::AndroidKey, 0x0224);
  check("ANDROID RECENTS", Action::AndroidKey, 0x029F);
  check("ANDROID ALL_APPS", Action::AndroidKey, 0x01A2);
  check("ANDROID VOLUME_UP", Action::AndroidKey, 0x00E9);
  check("ANDROID VOLUME_DOWN", Action::AndroidKey, 0x00EA);
  check("ANDROID VOLUME_MUTE", Action::AndroidKey, 0x00E2);
  check("KEY HOME", Action::Key, 74);
  check("POINT 0 32767", Action::Point, 0, 32767);
  check("TAP 100 200", Action::Tap, 100, 200);
  check("DOUBLE_TAP 1 2", Action::DoubleTap, 1, 2);

  char swipe[] = "SWIPE 0 32767 32767 0";
  Command parsed;
  assert(bridge::parse(swipe, parsed) == ParseError::None);
  assert(parsed.action == Action::Swipe && parsed.first == 0 && parsed.second == 32767);
  assert(parsed.endX == 32767 && parsed.endY == 0 && parsed.durationMs == 500);
  char drag[] = "DRAG 10 20 30 40 501";
  assert(bridge::parse(drag, parsed) == ParseError::None);
  assert(parsed.action == Action::Drag && parsed.endY == 40 && parsed.durationMs == 501);
  char hold[] = "LONG_PRESS 100 200";
  assert(bridge::parse(hold, parsed) == ParseError::None && parsed.durationMs == 1000);

  char pinch[] = "PINCH 100 200 50 200 300 200 350 200 600";
  assert(bridge::parse(pinch, parsed) == ParseError::None);
  assert(parsed.action == Action::Pinch && parsed.first == 100 && parsed.endX == 50);
  assert(parsed.secondStartX == 300 && parsed.secondEndX == 350 && parsed.durationMs == 600);
  reject("PINCH 0 0 1 1 0 0 2 2", ParseError::Range);
  reject("PINCH 0 0 1 1 2 2 1 1", ParseError::Range);
  reject("PINCH 0 0 1 1 2 2 3", ParseError::Argument);
  reject("PINCH 0 0 1 1 2 2 3 3 0", ParseError::Range);

  reject("", ParseError::Command);
  reject("UNKNOWN", ParseError::Command);
  reject("MOVE 128 0", ParseError::Range);
  reject("SCROLL -128", ParseError::Range);
  reject("KEY A 256", ParseError::Range);
  reject("KEY F25", ParseError::Argument);
  reject("KEY 0xE0", ParseError::Argument);
  reject("KEY A 999999999999999999999999", ParseError::Argument);
  reject("MODE BLE USB", ParseError::Argument);
  reject("MODE BLE_TOUCH USB", ParseError::Argument);
  reject("STATUS NOW", ParseError::Argument);
  reject("CLICK RIGHT 2", ParseError::Argument);
  reject("MOVE 1 2 3", ParseError::Argument);
  reject("MOVE 1", ParseError::Argument);
  reject("MOVE 0x 1", ParseError::Argument);
  reject("ANDROID", ParseError::Argument);
  reject("ANDROID HOME 1", ParseError::Argument);
  reject("ANDROID APP_SWITCH", ParseError::Argument);
  reject("ANDROID 0x0223", ParseError::Argument);
  reject("ANDROID_STATUS HOME", ParseError::Argument);
  reject("POINT -1 10", ParseError::Range);
  reject("TAP 32768 1", ParseError::Range);
  reject("DOUBLE_TAP 1 2 3", ParseError::Argument);
  reject("LONG_PRESS 2 3 0", ParseError::Range);
  reject("SWIPE 1 2 3 4 5001", ParseError::Range);
  reject("SWIPE 1 2 3", ParseError::Argument);
  reject("DRAG 1 2 3 4 500", ParseError::Range);
  reject("DRAG 1 2 3 4 501 6", ParseError::Argument);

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
