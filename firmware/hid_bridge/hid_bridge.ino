#include <Arduino.h>
#include <BLE.h>
#include <USB.h>
#include <USBHID.h>
#include <USBHIDConsumerControl.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>

#include "bridge_config.h"
#include "protocol.h"
#include "screen_gestures.h"
#include "touch_report.h"

#if ARDUINO_USB_MODE != 0 || ARDUINO_USB_CDC_ON_BOOT
#error "Select USB-OTG (TinyUSB) and disable USB CDC On Boot"
#endif

namespace {

USBHID usbHid;
USBHIDKeyboard usbKeyboard;
USBHIDMouse usbMouse;

constexpr uint8_t absoluteReportId = 3;
constexpr uint8_t touchReportId = 5;
constexpr uint8_t touchFeatureId = 6;

// 绝对坐标报告只描述位置。所有鼠标按键都由同一份相对鼠标报告管理。
#define BRIDGE_ABSOLUTE_REPORT                                           \
  HID_USAGE_PAGE(HID_USAGE_PAGE_DESKTOP),                                 \
  HID_USAGE(HID_USAGE_DESKTOP_MOUSE),                                     \
  HID_COLLECTION(HID_COLLECTION_APPLICATION),                            \
    HID_REPORT_ID(absoluteReportId)                                      \
    HID_USAGE(HID_USAGE_DESKTOP_POINTER),                                 \
    HID_COLLECTION(HID_COLLECTION_PHYSICAL),                             \
      HID_USAGE(HID_USAGE_DESKTOP_X), HID_USAGE(HID_USAGE_DESKTOP_Y),      \
      HID_LOGICAL_MIN(0), HID_LOGICAL_MAX_N(bridge::kMaxCoordinate, 2),    \
      HID_REPORT_SIZE(16), HID_REPORT_COUNT(2),                          \
      HID_INPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE),                   \
    HID_COLLECTION_END,                                                  \
  HID_COLLECTION_END

constexpr uint8_t absoluteReportMap[] = {BRIDGE_ABSOLUTE_REPORT};

class UsbAbsolutePointer : public USBHIDDevice {
 public:
  UsbAbsolutePointer() { USBHID::addDevice(this, sizeof(absoluteReportMap)); }

  uint16_t _onGetDescriptor(uint8_t *buffer) override {
    memcpy(buffer, absoluteReportMap, sizeof(absoluteReportMap));
    return sizeof(absoluteReportMap);
  }
};

UsbAbsolutePointer usbAbsolutePointer;
USBHIDConsumerControl usbConsumer;

constexpr uint8_t reportMap[] = {
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(HID_REPORT_ID_KEYBOARD)),
    TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(HID_REPORT_ID_MOUSE)),
    BRIDGE_ABSOLUTE_REPORT,
    TUD_HID_REPORT_DESC_CONSUMER(HID_REPORT_ID(HID_REPORT_ID_CONSUMER_CONTROL)),
};
#undef BRIDGE_ABSOLUTE_REPORT

#define BRIDGE_TOUCH_CONTACT \
      HID_USAGE_PAGE(HID_USAGE_PAGE_DIGITIZER), \
      HID_USAGE(HID_USAGE_DIGITIZER_FINGER), \
      HID_COLLECTION(HID_COLLECTION_LOGICAL), \
        HID_USAGE(HID_USAGE_DIGITIZER_TIP_SWITCH), \
        HID_LOGICAL_MIN(0), HID_LOGICAL_MAX(1), \
        HID_REPORT_SIZE(1), HID_REPORT_COUNT(1), \
        HID_INPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE), \
        HID_REPORT_SIZE(7), HID_REPORT_COUNT(1), \
        HID_INPUT(HID_CONSTANT), \
        HID_USAGE(HID_USAGE_DIGITIZER_CONTACT_IDENTIFIER), \
        HID_LOGICAL_MIN(0), HID_LOGICAL_MAX(127), \
        HID_REPORT_SIZE(8), HID_REPORT_COUNT(1), \
        HID_INPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE), \
        HID_USAGE_PAGE(HID_USAGE_PAGE_DESKTOP), \
        HID_USAGE(HID_USAGE_DESKTOP_X), HID_USAGE(HID_USAGE_DESKTOP_Y), \
        HID_LOGICAL_MIN(0), HID_LOGICAL_MAX_N(bridge::kMaxCoordinate, 2), \
        HID_REPORT_SIZE(16), HID_REPORT_COUNT(2), \
        HID_INPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE), \
      HID_COLLECTION_END,

constexpr uint8_t touchReportMap[] = {
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(HID_REPORT_ID_KEYBOARD)),
    TUD_HID_REPORT_DESC_CONSUMER(HID_REPORT_ID(HID_REPORT_ID_CONSUMER_CONTROL)),
    HID_USAGE_PAGE(HID_USAGE_PAGE_DIGITIZER),
    HID_USAGE(HID_USAGE_DIGITIZER_TOUCH_SCREEN),
    HID_COLLECTION(HID_COLLECTION_APPLICATION),
      HID_REPORT_ID(touchReportId)
      BRIDGE_TOUCH_CONTACT
      BRIDGE_TOUCH_CONTACT
      HID_USAGE_PAGE(HID_USAGE_PAGE_DIGITIZER),
      HID_USAGE(HID_USAGE_DIGITIZER_CONTACT_COUNT),
      HID_LOGICAL_MIN(0), HID_LOGICAL_MAX(bridge::kMaxTouchContacts),
      HID_REPORT_SIZE(8), HID_REPORT_COUNT(1),
      HID_INPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE),
      HID_REPORT_ID(touchFeatureId)
      HID_USAGE(0x55),  // Contact Count Maximum
      HID_REPORT_SIZE(8), HID_REPORT_COUNT(1),
      0xb1, 0x02,  // Feature(Data, Variable, Absolute)
    HID_COLLECTION_END,
};

#undef BRIDGE_TOUCH_CONTACT

enum class Mode { Usb, Ble, BleTouch };
Mode mode = Mode::Usb;

bool touchMode() { return mode == Mode::BleTouch; }

const char *modeReply() {
  switch (mode) {
    case Mode::Usb: return "OK MODE USB";
    case Mode::Ble: return "OK MODE BLE";
    case Mode::BleTouch: return "OK MODE BLE_TOUCH";
  }
  return "ERR MODE";
}
BLEServer bleServer;
BLECharacteristic bleKeyboard;
BLECharacteristic bleMouse;
BLECharacteristic bleAbsolute;
BLECharacteristic bleConsumer;
bool consumerReleasePending = false;
bridge::LineReader input;

void stopBle() {
  BLE.end();
  bleKeyboard = {};
  bleMouse = {};
  bleAbsolute = {};
  bleConsumer = {};
  bleServer = {};
  mode = Mode::Usb;
}

bool selectBle(Mode requested) {
  const bool touch = requested == Mode::BleTouch;
  if (!BLE.begin(touch ? bridge::config::bleTouchName : bridge::config::bleName)) {
    return false;
  }
  auto security = BLE.getSecurity();
  security.setIOCapability(BLEIOCapability::NoInputNoOutput);
  security.setAuthenticationMode(true, false, true);

  bleServer = BLE.createServer();
  bleServer.onConnect([](BLEServer, const BLEConnInfo &peer) {
    BLE.getSecurity().startSecurity(peer);
  });
  bleServer.onDisconnect([](BLEServer, const BLEConnInfo &, uint8_t) {
    if (!BLE.isEnding()) {
      BLE.startAdvertising();
    }
  });

  BLEHIDDevice hid(bleServer);
  hid.hidInfo(0, 0x01);
  if (touch) {
    hid.reportMap(touchReportMap, sizeof(touchReportMap));
    auto contacts = hid.featureReport(touchFeatureId);
    contacts.setValue(&bridge::kMaxTouchContacts, 1);
  } else {
    hid.reportMap(reportMap, sizeof(reportMap));
  }
  bleKeyboard = hid.inputReport(HID_REPORT_ID_KEYBOARD);
  if (!touch) {
    bleMouse = hid.inputReport(HID_REPORT_ID_MOUSE);
  }
  bleConsumer = hid.inputReport(HID_REPORT_ID_CONSUMER_CONTROL);
  bleAbsolute = hid.inputReport(touch ? touchReportId : absoluteReportId);
  hid.outputReport(HID_REPORT_ID_KEYBOARD);
  hid.setBatteryLevel(100);

  auto adv = BLE.getAdvertising();
  adv.setAppearance(BLE_APPEARANCE_HID_KEYBOARD);
  adv.setScanResponse(true);
  if (!bleServer.start() || !adv.start()) {
    stopBle();
    return false;
  }
  mode = requested;
  return true;
}

BLEConnInfo encryptedPeer() {
  const auto links = bleServer.getConnections();
  if (links.size() == 1 && links.front().isEncrypted()) {
    return links.front();
  }
  return {};
}

bool ready() {
  if (mode == Mode::Usb) {
    return usbHid.ready();
  }
  const auto peer = encryptedPeer();
  return peer && bleKeyboard.isSubscribed(peer.getHandle()) &&
         (touchMode() || bleMouse.isSubscribed(peer.getHandle()));
}

bool report(uint8_t reportId, const void *data, size_t size) {
  if (mode == Mode::Usb) {
    return usbHid.SendReport(reportId, data, size);
  }
  const auto peer = encryptedPeer();
  BLECharacteristic *characteristic = nullptr;
  switch (reportId) {
    case HID_REPORT_ID_KEYBOARD: characteristic = &bleKeyboard; break;
    case HID_REPORT_ID_MOUSE: characteristic = &bleMouse; break;
    case absoluteReportId:
    case touchReportId: characteristic = &bleAbsolute; break;
    case HID_REPORT_ID_CONSUMER_CONTROL: characteristic = &bleConsumer; break;
    default: return false;
  }
  return peer && characteristic->isSubscribed(peer.getHandle()) &&
         static_cast<bool>(characteristic->notify(peer.getHandle(), static_cast<const uint8_t *>(data), size));
}

bool keyboardReport(uint8_t key = 0, uint8_t modifiers = 0) {
  hid_keyboard_report_t value{};
  value.modifier = modifiers;
  value.keycode[0] = key;
  return report(HID_REPORT_ID_KEYBOARD, &value, sizeof(value));
}

bool mouseReport(int8_t x = 0, int8_t y = 0, uint8_t buttons = 0, int8_t wheel = 0, int8_t pan = 0) {
  const hid_mouse_report_t value{buttons, x, y, wheel, pan};
  return report(HID_REPORT_ID_MOUSE, &value, sizeof(value));
}

int touchX = 0;
int touchY = 0;
bool touchPressed = false;

bool touchReport(bool pressed) {
  const auto value = bridge::touchReport(touchX, touchY, pressed);
  return report(touchReportId, value.data(), value.size());
}

bool absolutePosition(int x, int y) {
  if (touchMode()) {
    touchX = x;
    touchY = y;
    return !touchPressed || touchReport(true);
  }
  const int16_t coordinates[] = {static_cast<int16_t>(x), static_cast<int16_t>(y)};
  return report(absoluteReportId, coordinates, sizeof(coordinates));
}

bool screenButton(bool pressed) {
  if (touchMode()) {
    touchPressed = pressed;
    return touchReport(pressed);
  }
  return mouseReport(0, 0, pressed ? MOUSE_LEFT : 0);
}

bridge::ScreenGestures screen(
    absolutePosition, screenButton, [](unsigned durationMs) { delay(durationMs); },
    []() -> uint32_t { return millis(); }, bridge::config::tapMilliseconds
);

bridge::StreamTouch streamTouch(
    [](int x, int y, bool pressed) {
      const auto value = bridge::touchReport(x, y, pressed);
      return report(touchReportId, value.data(), value.size());
    }, []() -> uint32_t { return millis(); }
);

bridge::PinchGesture pinch(
    [](int x1, int y1, int x2, int y2, bool pressed) {
      const auto value = bridge::touchReport(x1, y1, pressed, x2, y2, true);
      return report(touchReportId, value.data(), value.size());
    }, [](unsigned durationMs) { delay(durationMs); }, []() -> uint32_t { return millis(); }
);

bool screenReady() {
  if (mode == Mode::Usb) {
    return usbHid.ready();
  }
  const auto peer = encryptedPeer();
  return peer && bleAbsolute.isSubscribed(peer.getHandle()) &&
         (touchMode() || bleMouse.isSubscribed(peer.getHandle()));
}

bool androidReady() {
  if (mode == Mode::Usb) {
    return usbHid.ready();
  }
  const auto peer = encryptedPeer();
  return peer && bleConsumer.isSubscribed(peer.getHandle());
}

bool consumerReport(uint16_t usage) {
  const uint8_t value[] = {static_cast<uint8_t>(usage), static_cast<uint8_t>(usage >> 8)};
  return report(HID_REPORT_ID_CONSUMER_CONTROL, value, sizeof(value));
}

bool releaseAndroid() {
  if (!consumerReleasePending) {
    return true;
  }
  for (int attempt = 0; attempt < 3; ++attempt) {
    if (consumerReport(0)) {
      consumerReleasePending = false;
      return true;
    }
    if (attempt < 2) {
      delay(15);
    }
  }
  return false;
}

bool androidKey(uint16_t usage) {
  if (!androidReady() || !releaseAndroid()) {
    return false;
  }
  // 即使按下报告失败，主机也可能已处理该报告，仍需尝试释放。
  consumerReleasePending = true;
  const bool pressed = consumerReport(usage);
  if (pressed) {
    delay(bridge::config::tapMilliseconds);
  }
  const bool released = releaseAndroid();
  return pressed && released;
}

const char *sent(bool ok) {
  return ok ? "OK HID_SENT" : "ERR HID_SEND";
}

bool releaseReport(bool keyboard) {
  for (int attempt = 0; attempt < 3; ++attempt) {
    if (keyboard ? keyboardReport() : mouseReport()) {
      return true;
    }
    delay(15);
  }
  return false;
}

const char *selectMode(Mode requested) {
  if (requested == mode) {
    return modeReply();
  }
  if (!streamTouch.release() || !screen.release() || !pinch.release() || !releaseAndroid()) {
    return "ERR HID_SEND";
  }
  if (mode != Mode::Usb) {
    stopBle();
  }
  return requested == Mode::Usb || selectBle(requested) ? modeReply() : "ERR BLE_START";
}

const char *run(const bridge::Command &command) {
  using bridge::Action;
  switch (command.action) {
    case Action::Ping:
      return "OK ESP32_HID_BRIDGE 1";
    case Action::Info:
      return modeReply();
    case Action::Status:
      return ready() ? "OK HID_READY" : "OK HID_WAITING";
    case Action::TouchStream:
      return touchMode() ? "OK TOUCH_STREAM" : "ERR MODE";
    case Action::TouchDown:
    case Action::TouchMove:
    case Action::TouchUp:
      return touchMode() ? sent(
          screenReady() && screen.release() && pinch.release() && streamTouch.execute(command)
      ) : "ERR MODE";
    case Action::ScreenStatus:
      return screenReady() ? "OK SCREEN_READY" : "OK SCREEN_WAITING";
    case Action::AndroidStatus:
      return androidReady() ? "OK ANDROID_READY" : "OK ANDROID_WAITING";
    case Action::AndroidKey:
      return sent(androidKey(command.first));
    case Action::Usb:
      return selectMode(Mode::Usb);
    case Action::Ble:
      return selectMode(Mode::Ble);
    case Action::BleTouch:
      return selectMode(Mode::BleTouch);
    case Action::Point:
      return touchMode() ? "ERR MODE" : sent(screen.execute(command));
    case Action::Tap:
    case Action::DoubleTap:
    case Action::LongPress:
    case Action::Swipe:
    case Action::Drag:
      return sent((!touchMode() || (screenReady() && streamTouch.release() && pinch.release())) && screen.execute(command));
    case Action::Pinch:
      return touchMode() ? sent(screenReady() && streamTouch.release() && screen.release() && pinch.execute(command)) : "ERR MODE";
    case Action::Move:
      return touchMode() ? "ERR MODE" : sent(screen.release() && mouseReport(command.first, command.second));
    case Action::Scroll:
      return touchMode() ? "ERR MODE" : sent(screen.release() && mouseReport(0, 0, 0, command.first, command.second));
    case Action::Key:
    case Action::Click: {
      const bool keyboard = command.action == Action::Key;
      if (!keyboard && touchMode()) {
        return "ERR MODE";
      }
      if (!keyboard && !screen.release()) {
        return "ERR HID_SEND";
      }
      const bool pressed = keyboard ? keyboardReport(command.first, command.second) : mouseReport(0, 0, command.first);
      delay(bridge::config::tapMilliseconds);
      const bool released = releaseReport(keyboard);
      return sent(pressed && released);
    }
    case Action::Release: {
      const bool keyReleased = releaseReport(true);
      const bool mouseReleased = touchMode() || releaseReport(false);
      const bool screenReleased = screen.release();
      const bool pinchReleased = pinch.release();
      const bool streamReleased = streamTouch.release();
      const bool androidReleased = releaseAndroid();
      return sent(keyReleased && mouseReleased && screenReleased && pinchReleased && streamReleased && androidReleased);
    }
  }
  return "ERR COMMAND";
}
}  // namespace

void setup() {
  using namespace bridge::config;
  Serial0.begin(uartBaud, SERIAL_8N1, uartRx, uartTx);
  USB.productName(usbName);
  usbHid.begin();
  USB.begin();
  if (bootInBleMode) {
    selectBle(Mode::Ble);
  }
  Serial0.println("READY ESP32_HID_BRIDGE 1");
}

void loop() {
  streamTouch.expire();
  while (Serial0.available()) {
    streamTouch.expire();
    const auto result = input.push(Serial0.read());
    if (result == bridge::LineReader::Result::Pending) {
      continue;
    }
    if (result == bridge::LineReader::Result::Invalid) {
      Serial0.println("ERR LINE");
      continue;
    }
    bridge::Command command;
    switch (bridge::parse(input.line(), command)) {
      case bridge::ParseError::None: Serial0.println(run(command)); break;
      case bridge::ParseError::Argument: Serial0.println("ERR ARGUMENT"); break;
      case bridge::ParseError::Range: Serial0.println("ERR RANGE"); break;
      case bridge::ParseError::Command: Serial0.println("ERR COMMAND"); break;
    }
  }
  delay(1);
}
