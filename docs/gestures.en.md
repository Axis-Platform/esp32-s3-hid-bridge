# Screen-coordinate gestures

[简体中文](gestures.md) · English

The API follows Axis Device Control names, pixel origin, and default durations. Mouse modes send absolute position and left mouse button reports. [BLE touchscreen](#ble-touchscreen) sends contact reports. Check absolute mouse placement, mouse gestures, or touchscreen gestures in the target application as needed.

## Dimensions and positioning

Use the logical width and height of the target display in pixels, with the same orientation as the target. The top-left pixel is `(0, 0)` and the bottom-right pixel is `(width-1, height-1)`. Convert coordinates from resized, cropped, or rotated images back to the target display first.

The bridge linearly maps each pixel axis to the HID range of 0–32767, rounding to the nearest integer. A one-pixel axis maps to 0. The host handles display selection, scaling, and rotation. On a multi-display setup, verify the destination display, placement, and scaling. In mouse mode, you can move the pointer to the intended display first and then check where `POINT` lands.

## Python API

This example uses mouse mode. Check that USB or BLE keyboard and mouse mode is active, then confirm the target display and coordinate mapping with `POINT`.

```python
from esp32_hid_bridge import HidBridge

with HidBridge("/dev/cu.usbserial-example") as bridge:
    screen = bridge.screen(width=1920, height=1080)
    if not screen.is_ready():
        raise RuntimeError("The coordinate report channel is waiting for the host")
    screen.point(960, 540)
    screen.tap(960, 540)
    screen.long_press(960, 540, duration_ms=800)
    screen.swipe(1400, 540, 500, 540, duration_ms=300)
```

| Method | Behavior |
| --- | --- |
| `get_screen_size()` | Returns the configured dimensions as `{"width": w, "height": h}`. The bridge cannot query the target's display dimensions over HID |
| `is_ready()` | Checks report transport. Verify placement on the target once the channel is ready |
| `point(x, y)` | Moves the pointer without pressing a button |
| `tap(x, y)` | Clicks once and returns `{"value": t}`, where `t` is local `time.perf_counter()` in seconds after the serial success response |
| `double_tap(x, y)` | Clicks twice at one point. The firmware waits 80 ms after sending the first release before attempting the second press |
| `long_press(x, y, duration_ms=1000)` | Holds the button at one position and releases |
| `swipe(x1, y1, x2, y2, duration_ms=500)` | Presses at the start, moves immediately in a straight line, and releases at the endpoint |
| `drag(x1, y1, x2, y2, duration_ms=1000)` | Holds at the start for 500 ms, moves, and releases at the endpoint. The duration includes the initial hold |

Use the `tap` timestamp for log correlation. For head-unit response-time measurements, use a synchronized stimulus timestamp and the observed UI or audio response to measure latency.

Long press and swipe accept 1–5000 ms. Drag accepts 501–5000 ms. The firmware schedules holds and movement to this duration, skipping intermediate samples if transport falls behind while keeping the endpoint. Transport waiting can add to total elapsed time. The Python and CLI pixel interfaces allow extra response time for timed gestures. Set your own timeout when sending raw serial commands.

## CLI and raw serial

- With `--screen 1920 1080`, commands such as `POINT 960 540` and `TAP 960 540` use pixels.
- Without `--screen`, gesture coordinates are passed through as HID values in the range of 0–32767 per axis. Pixel mode uses decimal integers.
- `MOVE` always sends a relative displacement. `CLICK` clicks at the current pointer position. The pixel option does not change either command.

## Verify the target

For mouse mode, first establish the [ordinary-peripheral baseline](cockpit-testing.en.md#check-the-head-unit-with-ordinary-peripherals).

1. Open a safe test UI. Connect over USB or BLE and wait for `SCREEN_STATUS` to return `OK SCREEN_READY`.
2. Use `POINT` to check the center and at least two widely separated points. If the pointer does not move, lands on another display, or is offset, resolve absolute-pointer support, display routing, or mapping before clicking.
3. Verify click, double-click, and long press in the target UI.
4. Use a control that supports dragging to verify endpoints and direction. Drag holds at the start before moving.
5. Test both transports separately. If a BLE host retains an old HID descriptor after a firmware change, forget the device in Bluetooth settings and pair it again.

`OK HID_SENT` confirms the device-side transport result. Confirm position, press and release, and the app's response on the target. After a gesture failure, the firmware attempts to release the left button or touch contact and requires release before starting another coordinate gesture. If necessary, reconnect the target and use `RELEASE`.

## BLE touchscreen

`MODE BLE_TOUCH` sends a single touch contact for `TAP`, `DOUBLE_TAP`, `LONG_PRESS`, `SWIPE`, and `DRAG`. After forgetting the previous BLE pairing, pair **ESP32 HID Touch**. `SCREEN_STATUS` reports touch availability. Use visible test targets to verify contact positions across the display. `POINT` has no hover equivalent in this mode.

Some hosts rotate external touch coordinates to match the display. Configure the caller's inverse rotation before sending coordinates, and verify it again after changing the display orientation. The standalone CLI and Python screen API scale the supplied pixel axes directly.

Firmware 0.5.0 adds `screen.pinch(ax, ay, ax_end, ay_end, bx, by, bx_end, by_end, duration_ms=500)`
in `BLE_TOUCH`. Pass the start and end positions of finger A, then those of finger B,
in the configured screen pixel space. Move the points apart to zoom in and closer
together to zoom out. The two start points must differ, and so must the two endpoints. Re-pair after upgrading and verify zoom in the target application.

Firmware 0.6.0 adds live press, move, and release. [Live touch commands and recovery](protocol.en.md#live-touch)
