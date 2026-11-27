# Smart cockpit testing and head-unit compatibility

[简体中文](cockpit-testing.md) · English

The ESP32-S3 supplies repeatable keyboard and mouse **stimulus** to the head-unit HMI. Use a separate **observation** path for the screen, sound, or test logs. Base the **verdict** on the state or feedback defined by the test.

| Scenario | Stimulus | Example observation and verdict |
| --- | --- | --- |
| Menu or page navigation | `TAP` or arrow keys followed by Enter | The specified page opens or the target control gains focus |
| App or media list | `SCROLL`, or `SWIPE` in a validated UI | The list moves in the expected direction and the target entry appears |
| Search or test text field | A sequence of `KEY` commands | The expected characters appear with the intended keyboard layout |
| Long press or drag and drop | `LONG_PRESS` or `DRAG` | The expected menu opens or the control moves to the expected location |

HID input support does not establish that the head unit exposes a screen or audio output interface. Use a camera for screen observation, a microphone for sound, or an approved screen, audio, or application-log capture path. `OK HID_SENT` reports transport status. Functional and latency verdicts need target-side evidence.

## Check the head unit with ordinary peripherals

Use a safe test page on an isolated bench or while the vehicle is parked. Record the head-unit model, software version, target display, app, and port or Bluetooth mode.

| Check | Procedure | Pass criteria |
| --- | --- | --- |
| USB HID | Plug a known-good wired USB mouse directly into a head-unit data port. Check the vehicle documentation for a USB host port if needed | The pointer moves on the target display, and clicking and scrolling work in the target app. If the test needs a keyboard, verify a wired keyboard separately in a test field |
| BLE HID | Put a mouse known to support direct BLE HID into pairing mode. Find, pair, and connect it in the head unit's Bluetooth settings | The head unit discovers and pairs the mouse, and the pointer moves and clicks on the target display. If the test needs a keyboard, verify a BLE HID keyboard separately |
| Head-unit output observation | Change a test page or trigger a known sound while checking the observation camera or approved capture path | Page, control, and state changes are visible, or the expected sound is captured. For response-time tests, record timestamps that correlate stimulus and observation |

USB power, USB storage, and phone projection are separate capabilities. Bluetooth calling, media streaming, Classic Bluetooth HID, and a mouse connected through its 2.4 GHz USB receiver do not establish BLE HID support. Select BLE pairing mode on a dual-mode mouse. [Android USB host overview](https://developer.android.com/develop/connectivity/usb/host) · [Bluetooth HID over GATT specification](https://www.bluetooth.com/specifications/specs/hid-over-gatt-profile-1-0/)

Android's input framework supports standard HID keyboards and mice. Android Automotive compatibility requirements depend on device category, port, and capability. Check the actual vehicle, software version, port, and application. An Android or Bluetooth label alone does not establish BLE keyboard/mouse or absolute-pointer support. [AOSP input framework](https://source.android.com/docs/core/interaction/input) · [Android 16 Compatibility Definition](https://source.android.com/docs/compatibility/16/android-16-cdd)

On a bench where ADB debugging is authorized, OS input-device and display-routing diagnostics can provide supporting evidence. Verify actual input and UI feedback on the head unit for acceptance. [AOSP input-event diagnostics](https://source.android.com/docs/core/interaction/input/getevent) · [AOSP multi-display input routing](https://source.android.com/docs/core/display/multi_display/input-routing)

## Connect the bridge and record verdicts

1. **Connect or pair.** Keep the PC connected to the board's UART port. For USB, connect native OTG to the head-unit port that passed the baseline. For BLE, enter `MODE BLE` in the same serial session and pair `ESP32 HID Bridge` on the head unit.
2. **Verify basic input.** Wait for `STATUS` to return `OK HID_READY`, then send `MOVE 30 0` and `CLICK LEFT`. Send `KEY A` into a test field if the test needs a keyboard. Observe the results on the head unit.
3. **Verify absolute positioning.** Start the CLI with the actual display dimensions using `--screen WIDTH HEIGHT`. Check `SCREEN_STATUS`. Once ready, use `POINT` to check the center and widely separated points. Send coordinate gestures after confirming the intended display and position.
4. **Verify each gesture.** Check click, double-click, long press, swipe, and drag in the target app. A regular mouse establishes the relative-movement and button baseline. `POINT` establishes absolute positioning. Check the app's gesture behavior separately.
5. **Record results.** Record connection or pairing, relative mouse input, keyboard input, absolute positioning, each gesture, and screen or audio observation as pass, fail, or not tested. Include display, app, and transport. Add target-verified actions to the automated test.

If the head unit cannot discover or pair the reference BLE mouse, check for the BLE HID host role. If it pairs without moving the pointer, check focus and display routing in a UI known to accept a mouse. If the pointer reaches its endpoint without the expected app response, record position and app response separately and use an input method the app supports. [Configuration and pairing](setup-and-testing.en.md) · [Coordinate mapping and gestures](gestures.en.md)

## Android tablet reference test

One Android 13 tablet passed BLE pairing, A-key input, and relative mouse movement. The firmware acknowledged the `POINT` reports, and the observer saw no pointer jumps.

In a follow-up test, ADB observed the input while the ESP32 sent it over BLE. On the same mouse node, both relative movements produced kernel `EV_REL/REL_X/REL_Y` records and dispatched Android `MotionEvent` records. The two intervening `POINT` commands produced kernel `EV_ABS/ABS_X/ABS_Y` records with the commanded values. Neither produced a corresponding dispatched mouse movement. Android classified the device as an external mouse and used `Cursor Input Mapper`. This matches the relative-pointer mapping in AOSP. [AOSP cursor input mapper](https://android.googlesource.com/platform/frameworks/native/%2B/ffb977f389/services/inputflinger/reader/mapper/CursorInputMapper.cpp)

The A key and relative mouse movement passed on this tablet. Coordinate gestures require correct `POINT` placement and remain unverified. The result applies to this tablet, OS version, and BLE transport. Verify the actual head unit separately.
