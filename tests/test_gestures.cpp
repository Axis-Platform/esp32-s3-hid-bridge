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

int main() {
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
