#include <Arduino.h>
#include <BLE.h>
#include <USB.h>
#include <USBHID.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>

#include "bridge_config.h"
#include "protocol.h"

#if ARDUINO_USB_MODE != 0 || ARDUINO_USB_CDC_ON_BOOT
#error "Select USB-OTG (TinyUSB) and disable USB CDC On Boot"
#endif

namespace {

USBHID usbHid;
USBHIDKeyboard usbKeyboard;
USBHIDMouse usbMouse;

constexpr uint8_t reportMap[] = {
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(HID_REPORT_ID_KEYBOARD)),
    TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(HID_REPORT_ID_MOUSE)),
};

bool usingBle = false;
BLEServer bleServer;
BLECharacteristic bleKeyboard;
BLECharacteristic bleMouse;
bridge::LineReader input;

void stopBle() {
  BLE.end();
  bleKeyboard = {};
  bleMouse = {};
  bleServer = {};
}

bool selectBle() {
  if (usingBle) {
    return true;
  }
  if (!BLE.begin(bridge::config::bleName)) {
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
  hid.reportMap(reportMap, sizeof(reportMap));
  bleKeyboard = hid.inputReport(HID_REPORT_ID_KEYBOARD);
  bleMouse = hid.inputReport(HID_REPORT_ID_MOUSE);
  hid.outputReport(HID_REPORT_ID_KEYBOARD);
  hid.setBatteryLevel(100);

  auto adv = BLE.getAdvertising();
  adv.setAppearance(BLE_APPEARANCE_HID_KEYBOARD);
  adv.setScanResponse(true);
  if (!bleServer.start() || !adv.start()) {
    stopBle();
    return false;
  }
  usingBle = true;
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
  if (!usingBle) {
    return usbHid.ready();
  }
  const auto peer = encryptedPeer();
  return peer && bleKeyboard.isSubscribed(peer.getHandle()) && bleMouse.isSubscribed(peer.getHandle());
}

bool report(uint8_t reportId, const void *data, size_t size) {
  if (!usingBle) {
    return usbHid.SendReport(reportId, data, size);
  }
  const auto peer = encryptedPeer();
  auto &characteristic = reportId == HID_REPORT_ID_KEYBOARD ? bleKeyboard : bleMouse;
  return peer && characteristic.isSubscribed(peer.getHandle()) &&
         static_cast<bool>(characteristic.notify(peer.getHandle(), static_cast<const uint8_t *>(data), size));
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

const char *run(const bridge::Command &command) {
  using bridge::Action;
  switch (command.action) {
    case Action::Ping:
      return "OK ESP32_HID_BRIDGE 1";
    case Action::Info:
      return usingBle ? "OK MODE BLE" : "OK MODE USB";
    case Action::Status:
      return ready() ? "OK HID_READY" : "OK HID_WAITING";
    case Action::Usb:
      if (usingBle) {
        stopBle();
        usingBle = false;
      }
      return "OK MODE USB";
    case Action::Ble:
      return selectBle() ? "OK MODE BLE" : "ERR BLE_START";
    case Action::Move:
      return sent(mouseReport(command.first, command.second));
    case Action::Scroll:
      return sent(mouseReport(0, 0, 0, command.first, command.second));
    case Action::Key:
    case Action::Click: {
      const bool keyboard = command.action == Action::Key;
      const bool pressed = keyboard ? keyboardReport(command.first, command.second) : mouseReport(0, 0, command.first);
      delay(bridge::config::tapMilliseconds);
      const bool released = releaseReport(keyboard);
      return sent(pressed && released);
    }
    case Action::Release: {
      const bool keyReleased = releaseReport(true);
      const bool mouseReleased = releaseReport(false);
      return sent(keyReleased && mouseReleased);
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
    selectBle();
  }
  Serial0.println("READY ESP32_HID_BRIDGE 1");
}

void loop() {
  while (Serial0.available()) {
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
