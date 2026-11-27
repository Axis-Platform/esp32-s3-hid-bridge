# Screen-coordinate gestures

[简体中文](gestures.md) · English

The API follows Axis Device Control names, pixel origin, and default durations. The ESP32-S3 sends HID absolute pointer coordinates and left mouse button reports. Verify that the head unit supports absolute pointing and that the target application responds to the intended mouse gestures. Multi-touch requires a separate touch-input capability.

On the tested Mac, the USB test window received absolute positioning, click, double-click, and long press. Swipe and drag moved the pointer to the intended endpoint and delivered button down and up. The window received ordinary pointer motion without application-level drag events. Validate head-unit and BLE behavior separately.

On the tested Android 13 tablet, the kernel received absolute coordinates from BLE `POINT`, and the system pointer did not move. A-key input and relative mouse movement passed. [Android tablet reference test](cockpit-testing.en.md#android-tablet-reference-test)

## Dimensions and positioning

Use the logical width and height of the target display in pixels, with the same orientation as the target. The top-left pixel is `(0, 0)` and the bottom-right pixel is `(width-1, height-1)`. Convert coordinates from resized, cropped, or rotated images back to the target display first.

The bridge linearly maps pixels to the HID range of 0–32767. The host handles display selection, scaling, and rotation. On a multi-display setup, move the pointer to the intended screen and check placement at several points. On the tested Mac, absolute input mapped to the screen containing the pointer.

## Python API

```python
from esp32_hid_bridge import HidBridge

with HidBridge("/dev/cu.usbserial-example") as bridge:
    screen = bridge.screen(width=1920, height=1080)
    assert screen.is_ready()
    screen.point(960, 540)
    # Verify placement on the target before sending actual gestures.
    event = screen.tap(960, 540)
    screen.long_press(960, 540, duration_ms=800)
    screen.swipe(1400, 540, 500, 540, duration_ms=300)
```

| Method | Behavior |
| --- | --- |
| `get_screen_size()` | Returns the configured dimensions as `{"width": w, "height": h}`. The bridge cannot query the target's display dimensions over HID |
| `is_ready()` | Checks report transport. Verify placement on the target with `point` |
| `point(x, y)` | Moves the pointer without pressing a button |
| `tap(x, y)` | Clicks once and returns `{"value": t}`, where `t` is local `time.perf_counter()` in seconds after the serial success response |
| `double_tap(x, y)` | Clicks twice at one point. The interval between the first release and second press is 80 ms |
| `long_press(x, y, duration_ms=1000)` | Holds the button at one position and releases |
| `swipe(x1, y1, x2, y2, duration_ms=500)` | Presses at the start, moves immediately in a straight line, and releases at the endpoint |
| `drag(x1, y1, x2, y2, duration_ms=1000)` | Holds at the start for 500 ms, moves, and releases at the endpoint. The duration includes the initial hold |

Use the `tap` timestamp for log correlation. For head-unit response-time measurements, use an observed stimulus event or a visible change as the measurement reference.

Long press and swipe accept 1–5000 ms. Drag accepts 501–5000 ms. The firmware schedules holds and movement to this duration, skipping intermediate samples if transport falls behind while keeping the endpoint. Transport waiting can add to total elapsed time. The Python and CLI pixel interfaces allow extra response time for timed gestures. Set your own timeout when sending raw serial commands.

## CLI and raw serial

- With `--screen 1920 1080`, commands such as `POINT 960 540` and `TAP 960 540` use pixels.
- Without `--screen`, gesture coordinates are passed through in the HID range of 0–32767 per axis.
- `MOVE` always sends a relative displacement. `CLICK` clicks at the current pointer position. The pixel option does not change either command.

## Verify the target

First establish the [ordinary-peripheral baseline](cockpit-testing.en.md#check-the-head-unit-with-ordinary-peripherals).

1. Open a safe test UI. Connect over USB or BLE and query `SCREEN_STATUS`.
2. Use `POINT` to check the center and at least two widely separated points. If the pointer does not move, lands on another display, or is offset, resolve absolute-pointer support, display routing, or mapping before clicking.
3. Verify click, double-click, and long press in the target UI.
4. Use a control that supports dragging to verify endpoints and direction. Drag holds at the start before moving.
5. Test both transports separately. If a BLE host retains an old HID descriptor after a firmware change, forget the device in Bluetooth settings and pair it again.

`OK HID_SENT` confirms the device-side transport result. Confirm position, press and release, and the app's response on the target. After a gesture failure, the firmware attempts to release the left button and requires release before starting another coordinate gesture. If necessary, reconnect the target and use `RELEASE`.
