#include "../firmware/hid_bridge/screen_gestures.h"

#include <assert.h>
#include <set>
#include <vector>

struct Report {
  int x;
  int y;
  bool pressed;
  bool position;
  unsigned at;
};

std::vector<Report> reports;
std::set<size_t> failOn;
unsigned elapsed = 0;
unsigned reportLatency = 0;
int lastX = 0;
int lastY = 0;
bool held = false;

bool record(int x, int y, bool pressed, bool position) {
  reports.push_back({x, y, pressed, position, elapsed});
  elapsed += reportLatency;
  return failOn.count(reports.size()) == 0;
}

bool position(int x, int y) {
  if (!record(x, y, held, true)) {
    return false;
  }
  lastX = x;
  lastY = y;
  return true;
}

bool button(bool press) {
  if (!record(lastX, lastY, press, false)) {
    return false;
  }
  held = press;
  return true;
}

void wait(unsigned ms) {
  elapsed += ms;
}

uint32_t now() {
  return elapsed;
}

void reset() {
  reports.clear();
  failOn.clear();
  elapsed = 0;
  reportLatency = 0;
}

void check(size_t index, int x, int y, bool pressed, unsigned at) {
  const auto &sent = reports.at(index);
  assert(sent.x == x && sent.y == y && sent.pressed == pressed && sent.at == at);
}

struct PinchFrame {
  int x1, y1, x2, y2;
  bool pressed;
  unsigned at;
};

std::vector<PinchFrame> pinchFrames;

bool recordPinch(int x1, int y1, int x2, int y2, bool pressed) {
  pinchFrames.push_back({x1, y1, x2, y2, pressed, elapsed});
  return failOn.count(pinchFrames.size()) == 0;
}

void testPinch() {
  reset();
  bridge::PinchGesture pinch(recordPinch, wait, now);
  const bridge::Command command{bridge::Action::Pinch, 10, 20, 0, 20, 32, 30, 20, 40, 20};
  assert(pinch.execute(command));
  assert(pinchFrames.size() == 4);
  assert(pinchFrames[0].x1 == 10 && pinchFrames[0].x2 == 30 && pinchFrames[0].pressed);
  assert(pinchFrames[1].x1 == 5 && pinchFrames[1].x2 == 35 && pinchFrames[1].at == 16);
  assert(pinchFrames[2].x1 == 0 && pinchFrames[2].x2 == 40 && pinchFrames[2].pressed);
  assert(pinchFrames[3].at == 32 && !pinchFrames[3].pressed);

  pinchFrames.clear();
  failOn = {2, 3, 4, 5};
  assert(!pinch.execute(command));
  assert(pinchFrames.size() == 5 && !pinchFrames.back().pressed);
  assert(pinch.release());
  assert(pinchFrames.size() == 6 && !pinchFrames.back().pressed);
}

void testStreamTouch() {
  reset();
  using bridge::Action;
  bridge::StreamTouch stream([](int x, int y, bool pressed) {
    return record(x, y, pressed, true);
  }, now);
  assert(!stream.execute({Action::TouchMove, 1, 2}));
  assert(stream.execute({Action::TouchDown, 1, 2}));
  elapsed = 100;
  assert(stream.execute({Action::TouchMove, 3, 4}));
  elapsed = 1200;
  assert(stream.execute({Action::TouchMove, 3, 4}));
  assert(reports.size() == 2);
  elapsed = 2699;
  stream.expire();
  assert(reports.size() == 2);
  elapsed = 2700;
  failOn = {3};
  stream.expire();
  check(2, 3, 4, false, 2700);
  elapsed = 2750;
  stream.expire();
  check(3, 3, 4, false, 2750);
  assert(stream.execute({Action::TouchUp, 3, 4}));
  assert(reports.size() == 4);
  assert(stream.execute({Action::TouchDown, 5, 6}));
  assert(stream.execute({Action::TouchUp, 7, 8}));
  check(5, 7, 8, true, 2750);
  check(6, 7, 8, false, 2750);
}

int main() {
  testStreamTouch();
  testPinch();
  reset();
  using bridge::Action;
  bridge::ScreenGestures pointer(position, button, wait, now, 30);

  assert(pointer.execute({Action::Point, 7, 12}));
  assert(reports.size() == 1);
  check(0, 7, 12, false, 0);

  reset();
  assert(pointer.execute({Action::Tap, 15, 9}));
  assert(reports.size() == 3);
  check(0, 15, 9, false, 0);
  check(1, 15, 9, true, 0);
  check(2, 15, 9, false, 30);

  reset();
  assert(pointer.execute({Action::DoubleTap, 9, 12}));
  assert(reports.size() == 5);
  check(1, 9, 12, true, 0);
  check(2, 9, 12, false, 30);
  check(3, 9, 12, true, 110);
  check(4, 9, 12, false, 140);

  reset();
  assert(pointer.execute({Action::LongPress, 21, 42, 0, 0, 1000}));
  assert(reports.size() == 3);
  check(2, 21, 42, false, 1000);

  reset();
  assert(pointer.execute({Action::Swipe, 25, 0, 0, 30, 32}));
  assert(reports.size() == 5);
  check(1, 25, 0, true, 0);
  check(2, 13, 15, true, 16);
  check(3, 0, 30, true, 32);
  check(4, 0, 30, false, 32);
  assert(reports[0].position && !reports[1].position && reports[2].position);
  assert(reports[3].position && !reports[4].position);

  reset();
  assert(pointer.execute({Action::Drag, 0, 0, 30, 30, 532}));
  assert(reports.size() == 5);
  check(1, 0, 0, true, 0);
  check(2, 15, 15, true, 516);
  check(4, 30, 30, false, 532);

  reset();
  reportLatency = 25;
  assert(pointer.execute({Action::Swipe, 0, 0, 40, 40, 64}));
  assert(reports.size() == 6);
  check(2, 10, 10, true, 66);
  check(4, 40, 40, true, 116);
  check(5, 40, 40, false, 141);

  reset();
  failOn = {1};
  assert(!pointer.execute({Action::Tap, 10, 20}));
  assert(reports.size() == 1 && !reports.front().pressed);

  reset();
  failOn = {2};
  assert(!pointer.execute({Action::DoubleTap, 10, 20}));
  assert(reports.size() == 3);
  check(2, 10, 20, false, 0);

  reset();
  failOn = {3};
  assert(!pointer.execute({Action::Swipe, 0, 0, 30, 0, 32}));
  assert(reports.size() == 4);
  check(3, 0, 0, false, 16);

  reset();
  failOn = {3};
  assert(pointer.execute({Action::Tap, 10, 20}));
  assert(reports.size() == 4);
  check(3, 10, 20, false, 45);

  reset();
  failOn = {3, 4, 5, 6, 7, 8};
  assert(!pointer.execute({Action::Tap, 10, 20}));
  assert(!pointer.execute({Action::Tap, 100, 200}));
  assert(reports.size() == 8);
  check(7, 10, 20, false, 90);
  assert(pointer.release());
  check(8, 10, 20, false, 90);
  for (size_t i = 2; i < reports.size(); ++i) {
    assert(!reports[i].position);
  }
}
