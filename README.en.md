# ESP32-S3 HID Bridge

[简体中文](README.md) · English

A hardware input tool for smart cockpit HMI testing. A test PC sends UART commands to an ESP32-S3. The board delivers USB or Bluetooth Low Energy (BLE) keyboard and mouse input, or BLE touchscreen input, to the head unit. Use it for repeatable menu navigation, list scrolling, and text entry through a CLI, a Python client, or the serial protocol.

## Choose a board

The firmware in this repository targets **ESP32-S3**. For a first setup, choose an ESP32-S3 development board with both a USB-to-UART port and a native USB/OTG data port. For Bluetooth testing, connect the control PC over UART. If you already have an original ESP32, ESP32-C3/C6, or ESP32-S2, use an S3 board or port the firmware for the output mode you need. [Options for other chips](docs/setup-and-testing.en.md#board-compatibility)

## Check the head unit first

- **USB** — Choose a data port that supports USB host mode and HID. Plug in a known-good wired mouse and verify pointer movement, clicking, and scrolling in the target UI.
- **Bluetooth** — Use a mouse specifically known to support BLE HID (HID over GATT). Verify discovery, pairing, and actual input in the target UI. Bluetooth calling, audio streaming, and a mouse using its own 2.4 GHz USB receiver do not exercise BLE HID.
- **Coordinates and observation** — Check placement with `POINT` in mouse mode or by tapping visible test controls in touchscreen mode. Verify each gesture in the target app. Observe screen or audio output through a camera or an approved capture path.

Test on a bench or with the vehicle parked. [Head-unit compatibility checklist and test workflow](docs/cockpit-testing.en.md)

## Wiring

Connect the control PC to the board's USB-to-UART port. Connect or pair the target as shown below.

| Mode | Command | Target connection |
| --- | --- | --- |
| USB keyboard and mouse | `MODE USB` | Connect to the board's native USB/OTG port |
| BLE keyboard and mouse | `MODE BLE` | Pair **ESP32 HID Bridge** |
| BLE touchscreen | `MODE BLE_TOUCH` | Pair **ESP32 HID Touch** |

USB mode requires a board with a native USB data port separate from the USB-to-UART port. Use data-capable cables. BLE mode only needs the UART cable on the control side and requires BLE HID host support on the target.

## Build and flash

Clone the repository first. If you plan to maintain your own changes, fork it on GitHub and clone your fork.

```bash
git clone https://github.com/Axis-Platform/esp32-s3-hid-bridge.git
cd esp32-s3-hid-bridge
```

Run these commands in Bash with Arduino CLI and Arduino ESP32 core **4.0.0**. Windows users can also follow the Arduino IDE steps below. Back up the board's existing flash if needed. The example assumes 16 MB of flash. Change `FlashSize` to match your board. Set `port` to the board's USB-to-UART port and close any serial tool that is using it. [Install Arduino CLI](https://docs.arduino.cc/arduino-cli/installation)

```bash
esp32_index=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$esp32_index"
arduino-cli core install esp32:esp32@4.0.0 --additional-urls "$esp32_index"
arduino-cli board list

board='esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,UploadSpeed=460800'
port='<UART device path>'
arduino-cli compile --fqbn "$board" --build-path build firmware/hid_bridge
arduino-cli upload --fqbn "$board" --input-dir build --port "$port" firmware/hid_bridge
```

You can also use Arduino IDE. Follow Espressif's installation guide to add the board index, then install **esp32 by Espressif Systems 4.0.0** in Boards Manager. Open `firmware/hid_bridge/hid_bridge.ino` and select **ESP32S3 Dev Module**. Set **USB Mode** to **USB-OTG (TinyUSB)**, **USB CDC On Boot** to **Disabled**, and **Flash Size** to the board's actual flash capacity. Select the USB-to-UART port and upload. [Arduino ESP32 installation guide](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html)

## Send input

Install Python 3.10 or later. From the repository root, install the dependency and list the available ports.

```bash
python -m pip install -r requirements.txt
python -m serial.tools.list_ports -v
```

On macOS or Linux, replace the example path with the USB-to-UART port from the list. A common Linux port is `/dev/ttyUSB0`.

```bash
port='/dev/cu.usbserial-example'
python send_command.py "$port"
```

In Windows PowerShell, replace `COM5` with the actual port.

```powershell
$port = 'COM5'
python send_command.py "$port"
```

Enter `PING` in the open session and confirm the reply is `OK ESP32_HID_BRIDGE 1`. Keep the session open and enter subsequent commands one per line. USB is the default. To test a BLE keyboard and mouse, enter `MODE BLE`, keep the session open, pair on the target, and wait for `STATUS` to return `OK HID_READY` before sending input.

```text
MODE BLE
STATUS
MOVE 40 0
CLICK LEFT
KEY ENTER
SCROLL -1
MODE USB
```

You can also run `python -m pip install .` and start the session with `esp32-hid-bridge "$port"`. Run `python send_command.py "$port" STATUS` for a one-shot status check. Opening the serial port may reset the board and restore its configured startup mode. Keep one session open for sequences. Exit with Ctrl+D on POSIX or Ctrl+Z followed by Enter on Windows.

If the same computer receives the input, focus a test window and place the pointer over a safe test area before sending input.

## Bluetooth touchscreen mode

The head unit must recognize the BLE HID touchscreen and route its contacts to the intended display. This mode supports single-finger gestures, keyboard input, and system keys. Firmware 0.5.0 adds two-finger zoom. Firmware 0.6.0 adds live press, move, and release. Forget the old pairing and pair again when switching BLE modes or upgrading to firmware with a changed HID report descriptor. [Touchscreen setup and coordinate verification](docs/gestures.en.md#ble-touchscreen)

## Use screen coordinates

Set the target's logical display dimensions. Pixel coordinates go from top-left `(0, 0)` to bottom-right `(width-1, height-1)`. Close any previous session that still owns the port. Use the port set above and replace `1920 1080` with the target display's logical width and height.

```bash
python send_command.py "$port" --screen 1920 1080
```

Open a safe test page and enter the mode command in the new session. For touchscreen input, send `MODE BLE_TOUCH` and pair **ESP32 HID Touch** on the target. For other modes, see [Wiring](#wiring).

Send `SCREEN_STATUS` and wait for `OK SCREEN_READY`. In mouse mode, send `POINT 960 540` and observe the pointer. In touchscreen mode, use `TAP 960 540` on a visible test control at that position and observe its response. Check several widely spaced points before trying the following gestures. Adjust the coordinates to match your controls.

```text
TAP 960 540
DOUBLE_TAP 960 540
LONG_PRESS 960 540 800
SWIPE 1400 540 500 540 300
DRAG 500 540 1100 540 1000
```

In mouse mode the bridge uses absolute pointer positions and the left mouse button. Applications can handle mouse holds, dragging, and touchscreen gestures differently. [Coordinate mapping and gesture timing](docs/gestures.en.md)

## Python API

This example uses USB keyboard and mouse mode. Set your port and display dimensions, then confirm placement with `POINT` before running it.

```python
from esp32_hid_bridge import HidBridge

with HidBridge("/dev/cu.usbserial-example", timeout=5) as bridge:
    bridge.set_mode("USB")
    screen = bridge.screen(1920, 1080)
    if screen.is_ready():
        screen.point(960, 540)
        screen.tap(960, 540)
        screen.swipe(1400, 540, 500, 540, duration_ms=300)
```

Baud rate, reply timeout, and post-open settling time are configurable. Use one `with` session for a sequence.

- [Configuration, pairing, and hardware verification](docs/setup-and-testing.en.md)
- [Serial protocol and Python API](docs/protocol.en.md)
- [Android system keys and Python API](docs/android-keys.en.md)
- [Apache License 2.0](LICENSE)

## About Yuanmai

Yuanmai (元麦数智) focuses on industrial test automation and uses AI to improve how testing is done so test engineers can focus on testing itself. [Yuanmai website](https://www.yuanmai.net/)

Search for 元麦数智 on WeChat to find the official account.
