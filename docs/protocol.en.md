# Serial protocol and Python API

[简体中文](protocol.md) · English

## Framing

Use the USB-to-UART port. Defaults are 115200 baud, 8N1, and no flow control. Requests contain 1 to 63 printable ASCII characters and end with LF or CRLF. Commands and key names are case-sensitive. Wait for one reply before sending the next command. An oversized line or a line with a nonprintable byte, including a CR outside the final CRLF, is discarded through the next LF and returns `ERR LINE`. An empty or space-only line returns `ERR COMMAND`. The startup line `READY ESP32_HID_BRIDGE 1` may appear before the handshake.

Send `PING` first and expect `OK ESP32_HID_BRIDGE 1`. Responses are `OK <result>` or `ERR <code>`. The first switch to BLE may take longer because it initializes the BLE stack. Allow additional reply time if needed.

| Request | Behavior |
| --- | --- |
| `PING` | Read firmware identity and protocol version |
| `INFO` | Read the mode as `OK MODE USB`, `OK MODE BLE`, or `OK MODE BLE_TOUCH` |
| `STATUS` | Returns `OK HID_READY` or `OK HID_WAITING` |
| `MODE USB` / `MODE BLE` / `MODE BLE_TOUCH` | Selects the transport and returns `OK MODE <mode>`. You can select the current mode again |
| `KEY <key> [modifiers]` | Presses and releases a key |
| `MOVE <dx> <dy>` | Moves the mouse by relative units. Positive values generally move right and down |
| `CLICK [LEFT\|RIGHT\|MIDDLE]` | Presses and releases a mouse button. Default is left |
| `SCROLL <vertical> [horizontal]` | Sends relative scroll values. Horizontal defaults to zero |
| `RELEASE` | Attempts to release keyboard, mouse, and any pending coordinate gesture or system key |
| `SCREEN_STATUS` | Returns `OK SCREEN_READY` or `OK SCREEN_WAITING` for absolute mouse or touch reports, depending on the mode |
| `ANDROID_STATUS` | Returns `OK ANDROID_READY` or `OK ANDROID_WAITING` for the system-key report channel |
| `ANDROID <key>` | Presses and releases an [Android system key](android-keys.en.md), for example `ANDROID BACK` |
| `POINT <x> <y>` | Sets absolute position without a button press |
| `TAP <x> <y>` / `DOUBLE_TAP <x> <y>` | Clicks once or twice |
| `LONG_PRESS <x> <y> [duration_ms]` | Holds at one point. Default is 1000 ms |
| `SWIPE <x1> <y1> <x2> <y2> [duration_ms]` | Presses and moves immediately. Default is 500 ms |
| `DRAG <x1> <y1> <x2> <y2> [duration_ms]` | Holds at the start before moving. Default total is 1000 ms |
| `PINCH <a1x> <a1y> <a2x> <a2y> <b1x> <b1y> <b2x> <b2y> [duration_ms]` | Moves contacts A and B from their respective start points to their endpoints in sync. Default 500 ms. BLE_TOUCH only |
| `TOUCH_STREAM` | Probes live touch support. In BLE_TOUCH, returns `OK TOUCH_STREAM` |
| `TOUCH_DOWN <x> <y>` / `TOUCH_MOVE <x> <y>` / `TOUCH_UP <x> <y>` | Starts, updates or releases one BLE touch contact |

Movement and scroll accept −127 to 127 per axis in decimal or hexadecimal with a `0x` prefix. Key names include `A`–`Z`, `0`–`9`, `F1`–`F24`, `ENTER`, `ESC`, `BACKSPACE`, `TAB`, `SPACE`, `HOME`, `END`, `PAGEUP`, `PAGEDOWN`, `DELETE`, `UP`, `DOWN`, `LEFT`, and `RIGHT`. You can also send a keyboard-page HID Usage ID, from 4 to `0xA4`, such as `KEY 0x04`. A single digit represents that number key. The target keyboard layout determines the character a physical key produces.

Raw coordinates use the HID range of 0–32767. The CLI with `--screen WIDTH HEIGHT` and Python's `bridge.screen(width, height)` accept pixels. [Coordinate mapping and timing](gestures.en.md)

Modifiers are integers from 0 to 255. Bits 0–7 are left Ctrl, Shift, Alt, and GUI, followed by right Ctrl, Shift, Alt, and GUI. `KEY A 0x02` sends left Shift with A.

`OK HID_SENT` indicates a successful USB report transfer or a notification accepted by the BLE stack. Observe the target to verify that the application consumed the input. In USB mode all three status commands check the same HID endpoint. Both BLE profiles require exactly one connection, which must be encrypted. In mouse BLE mode, `STATUS` checks keyboard and relative mouse report subscriptions, `SCREEN_STATUS` checks absolute position and mouse button report subscriptions, and `ANDROID_STATUS` checks the Consumer Control report subscription. The firmware retries neutral reports a bounded number of times if a release fails.

| Error | Meaning |
| --- | --- |
| `ERR LINE` | Line is oversized or contains invalid bytes |
| `ERR COMMAND` | Unknown command |
| `ERR ARGUMENT` | Missing or malformed argument, or invalid key name |
| `ERR RANGE` | Value out of range |
| `ERR BLE_START` | BLE initialization or advertising failed |
| `ERR MODE` | Command unavailable in the current mode |
| `ERR HID_SEND` | Endpoint not ready or report delivery failed |

A timed-out input may have already executed. The Python client closes the serial connection and raises `TimeoutError` without retrying the command. Check the target before reconnecting. If `ERR HID_SEND` follows a failed system key or coordinate gesture, reconnect the same target if needed and try `RELEASE` before switching transports.

In `BLE_TOUCH`, `STATUS` checks the keyboard subscription and `SCREEN_STATUS` checks the touch report subscription. `POINT`, `MOVE`, `CLICK`, and `SCROLL` return `ERR MODE`; coordinate gestures send contact events. Forget the target's old BLE pairing before changing BLE profiles.
Firmware 0.6.0 introduces the live touch commands. Send updates while holding the contact. A `TOUCH_MOVE` at the current point renews the 1.5-second lease without emitting a redundant HID movement. On expiry the firmware attempts release and retries failed reports. Use `TOUCH_UP` or `RELEASE` during normal shutdown. The Python client exposes `screen.supports_touch_stream()` and `screen.touch(phase, x, y)`.

## Python API

| Method | Behavior |
| --- | --- |
| `HidBridge(port, *, baud=115200, timeout=3, settle=0.7)` | Creates the client. Entering the context opens UART and verifies the firmware identity |
| `set_mode("USB")` / `set_mode("BLE")` / `set_mode("BLE_TOUCH")` | Selects the transport |
| `is_ready()` | Returns the basic keyboard and mouse readiness reported by `STATUS` |
| `send(command, *, timeout=None)` | Sends a raw request and returns the full `OK …` reply. Accepts a per-request reply timeout |
| `key(usage, modifiers=0)` | Sends a named key or integer HID Usage ID |
| `move(x, y)` / `click(button="LEFT")` | Moves or clicks the mouse |
| `scroll(vertical, horizontal=0)` / `release()` | Scrolls or sends neutral reports |
| `android_ready()` / `android_key(key)` | Checks or sends [Android system keys](android-keys.en.md) |
| `screen(width, height)` | Creates a [pixel-coordinate interface](gestures.en.md#python-api) |

Device errors raise `BridgeError`. Invalid input raises `ValueError`. Serial errors use pySerial's `SerialException`, and timeouts raise `TimeoutError`. Requests and replies are serialized within a session. Keep one process in control of the serial port.
