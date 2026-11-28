#pragma once

namespace bridge::config {

inline constexpr unsigned long uartBaud = 115200;
// -1 使用 Arduino 板型定义的 UART0 引脚。
inline constexpr int uartRx = -1;
inline constexpr int uartTx = -1;

inline constexpr char usbName[] = "ESP32-S3 HID Bridge";
inline constexpr char bleName[] = "ESP32 HID Bridge";
inline constexpr char bleTouchName[] = "ESP32 HID Touch";
inline constexpr bool bootInBleMode = false;
inline constexpr unsigned tapMilliseconds = 30;

}  // namespace bridge::config
