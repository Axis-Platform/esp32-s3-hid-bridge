# Configuration, pairing, and verification

[简体中文](setup-and-testing.md) · English

Before connecting to a head unit, use the [cockpit compatibility checklist](cockpit-testing.en.md) to verify the target port, BLE HID, and app response.

## Firmware configuration

Edit `firmware/hid_bridge/bridge_config.h` and rebuild the sketch.

| Setting | Default | Purpose |
| --- | --- | --- |
| `uartBaud` | `115200` | UART baud rate. Match it with the client option `--baud` |
| `uartRx` / `uartTx` | `-1` | Use the board definition's UART0 pins, or specify the actual GPIOs |
| `usbName` | `ESP32-S3 HID Bridge` | USB product name |
| `bleName` | `ESP32 HID Bridge` | BLE advertising name. Use a short ASCII name |
| `bootInBleMode` | `false` | Start in USB mode by default. Set to true to attempt BLE at startup |
| `tapMilliseconds` | `30` | Time between button press and release for a tap |

Use `--baud`, `--timeout`, and `--settle` for the client's baud rate, reply timeout, and settling time after opening the serial port. List serial ports with pySerial:

```bash
python -m serial.tools.list_ports -v
```

## BLE pairing and mode switching

1. Connect the PC to the board's UART port and open a persistent control session.
2. Send `MODE BLE`. Select `ESP32 HID Bridge` in the target's Bluetooth settings.
3. Query `STATUS` from the UART session. Wait for `OK HID_READY` before sending input.
4. Send `MODE USB` to stop BLE and disconnect its current host. Selecting BLE again resumes advertising. A previously paired host can reconnect using its bond.

The bridge uses encrypted Just Works pairing with bonding. Pair in a controlled test environment to avoid another host connecting first. The native USB port may still enumerate in BLE mode. Input goes to the selected transport.

If the target discovers the bridge but fails to become ready, check BLE HID and report protocol support. To clear a stale pairing or descriptor cache, forget the device on the host, send `MODE USB`, then `MODE BLE` and pair again. If opening the UART on a Mac causes the device to disappear, try increasing `--settle` and keep the same session open.

## Automated tests

Run from the repository root:

```bash
python -m pip install -r requirements.txt pytest ruff
python -m pytest -q
ruff check .
ruff format --check .
c++ -std=c++17 -Wall -Wextra -Werror -pedantic firmware/hid_bridge/protocol.cpp tests/test_protocol.cpp -o /tmp/hid-protocol-test
/tmp/hid-protocol-test
c++ -std=c++17 -Wall -Wextra -Werror -pedantic firmware/hid_bridge/screen_gestures.cpp tests/test_gestures.cpp -o /tmp/hid-gesture-test
/tmp/hid-gesture-test
```

The C++ tests exercise the firmware parser and gesture state machine, including framing, invalid input recovery, bounds, event order, and release after report failures. The Python tests cover the handshake, wrong-device rejection, timeouts without retransmission, persistent sessions, and typed interfaces. On POSIX, they also exercise pySerial through a pseudo-terminal. GitHub Actions compiles the ESP32-S3 firmware.

## Hardware regression

Set the environment variable to run a serial smoke test. It checks repeated mode switching, invalid input, and recovery, then attempts to restore the initial mode. Close any other client using the serial port.

```bash
HID_BRIDGE_PORT="$port" python -m pytest -q tests/test_board.py
```

1. In USB mode, check target enumeration and wait for `STATUS` to report ready. Observe key press and release, mouse movement, and click press and release.
2. Switch to BLE. Before pairing, verify that `STATUS` reports waiting and an input command returns `ERR HID_SEND`.
3. After pairing, repeat the keyboard and mouse checks from step 1. Confirm that the input arrives over BLE.
4. Switch back to USB, then back to BLE. Check reconnection with the saved pairing. Record the target OS and pairing flow if you switch hosts or pair again.
5. Send out-of-range values, oversized frames, and invalid commands. Check that a subsequent `PING` or `STATUS` succeeds.
6. Use a dedicated test UI and follow the [coordinate-gesture verification steps](gestures.en.md#verify-the-target).

A serial acknowledgement, the pairing state, and events observed in the target application are separate evidence. Repeat the tests on the actual head unit or bench.
