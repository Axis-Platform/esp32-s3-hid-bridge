# ESP32-S3 HID Bridge

[简体中文](README.md) · English

A hardware input tool for smart cockpit HMI testing. A test PC sends UART commands to an ESP32-S3. The board delivers USB or Bluetooth Low Energy (BLE) keyboard and mouse input to the head unit. Use it for repeatable menu navigation, list scrolling, and text entry through a CLI, a Python client, or the serial protocol.

## Check the head unit first

- **USB** — Choose a data port that supports USB host mode and HID. Plug in a known-good wired mouse and verify pointer movement, clicking, and scrolling in the target UI.
- **Bluetooth** — Use a mouse specifically known to support BLE HID (HID over GATT). Verify discovery, pairing, and actual input in the target UI. Bluetooth calling, audio streaming, and a mouse using its own 2.4 GHz USB receiver do not exercise BLE HID.
- **Coordinates and observation** — After basic mouse input works, use `POINT` to check absolute positioning, then test each gesture. Observe screen or audio output through a camera or an approved capture path.

Test on a bench or with the vehicle parked. [Head-unit compatibility checklist and test workflow](docs/cockpit-testing.en.md)

## Wiring

| Mode | Control PC | Target receiving input |
| --- | --- | --- |
| USB | Connect to the board's USB-to-UART port | Connect to the board's native USB/OTG port |
| BLE | Connect to the board's USB-to-UART port | Pair **ESP32 HID Bridge** in Bluetooth settings |

USB mode requires a board with a native USB data port separate from the USB-to-UART port. Use data-capable cables. BLE mode only needs the UART cable on the control side and requires BLE HID host support on the target.

## Build and flash

Use Arduino CLI and Arduino ESP32 core **4.0.0**. Back up the board's existing flash if needed. The example assumes 16 MB of flash. Change `FlashSize` to match your board.

```bash
esp32_index=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$esp32_index"
arduino-cli core install esp32:esp32@4.0.0 --additional-urls "$esp32_index"

board='esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,UploadSpeed=460800'
port='<UART device path>'
arduino-cli compile --fqbn "$board" --build-path build firmware/hid_bridge
arduino-cli upload --fqbn "$board" --input-dir build --port "$port" firmware/hid_bridge
```

In Arduino IDE, select **ESP32S3 Dev Module**, **USB Mode → USB-OTG (TinyUSB)**, and **USB CDC On Boot → Disabled**. Select the USB-to-UART port for upload.

## Send input

Install Python 3.10 or later. From the repository root, run:

```bash
python -m pip install -r requirements.txt
python send_command.py "$port"
```

Enter one command per line in the same session. USB is the default. For BLE, enter `MODE BLE`, keep the session open, pair on the target, and wait for `STATUS` to return `OK HID_READY` before sending input.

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

Select `MODE BLE_TOUCH`, pair **ESP32 HID Touch**, and wait for `SCREEN_STATUS` to return `OK SCREEN_READY`. This mode supports single-finger gestures, keyboard input, and system keys. Firmware 0.5.0 adds two-finger zoom. Firmware 0.6.0 adds live press, move, and release. For Bluetooth mouse input, select `MODE BLE`. Forget the old pairing and pair again when switching BLE modes or upgrading to firmware with a changed HID report descriptor. [Touchscreen setup and coordinate verification](docs/gestures.en.md#ble-touchscreen)

## Use screen coordinates

Set the target's logical display dimensions. Pixel coordinates go from top-left `(0, 0)` to bottom-right `(width-1, height-1)`. Start a session with screen dimensions as shown below. Close the previous session first if it still owns the port. For BLE, send `MODE BLE` in the new session and wait for the target to reconnect or pair.

```bash
python send_command.py "$port" --screen 1920 1080
```

```text
SCREEN_STATUS
```

Wait for `OK SCREEN_READY`, then send `POINT 960 540`. Check its actual placement on the target before trying the following gestures.

```text
TAP 960 540
DOUBLE_TAP 960 540
LONG_PRESS 960 540 800
SWIPE 1400 540 500 540 300
DRAG 500 540 1100 540 1000
```

In mouse mode the bridge uses absolute pointer positions and the left mouse button. Applications can handle mouse holds, dragging, and touchscreen gestures differently. [Coordinate mapping and gesture timing](docs/gestures.en.md)

## Python API

Run this example after confirming the target display and coordinates with `POINT`.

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
