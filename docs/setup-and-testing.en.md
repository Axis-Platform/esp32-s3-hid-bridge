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
| `tapMilliseconds` | `30` | Firmware delay between press and release for `KEY`, `CLICK`, `ANDROID`, and each click of `TAP` or `DOUBLE_TAP` |

Use `--baud`, `--timeout`, and `--settle` for the client's baud rate, reply timeout, and settling time after opening the serial port. List serial ports with pySerial:

```bash
python -m serial.tools.list_ports -v
```

## BLE pairing and mode switching

1. Connect the PC to the board's UART port and open a persistent control session.
2. Send `MODE BLE`. Select `ESP32 HID Bridge` in the target's Bluetooth settings.
3. Query `STATUS` from the UART session. Wait for `OK HID_READY` before sending input.
4. A successful `MODE USB` stops BLE and disconnects its current host. Selecting BLE again resumes advertising. A previously paired host can reconnect using its bond.

The bridge uses encrypted Just Works pairing with bonding. Pair in a controlled test environment to avoid another host connecting first. The native USB port may still enumerate in BLE mode. Input goes to the selected transport.

If the target discovers the bridge but fails to become ready, check BLE HID and report protocol support. If the host may be using a stale pairing or descriptor cache, forget the device on the host, send `MODE USB` followed by `MODE BLE`, and pair again. Opening the serial port may reset the board and restore its startup mode. If the firmware is still booting when the client sends `PING`, increase `--settle`. During a test sequence, keep the same serial session open.

## Automated tests

From the repository root, use Python for the client tests. The last four commands use a POSIX shell and a C++17 compiler.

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

Set the environment variable to run a serial smoke test. It checks repeated mode switching, readiness replies, invalid commands, and serial recovery, then attempts to restore the initial mode. Close any other client using the serial port.

```bash
port='<UART device path>'
HID_BRIDGE_PORT="$port" python -m pytest -q tests/test_board.py
```

On Windows PowerShell, replace `COM5` with the actual port.

```powershell
$env:HID_BRIDGE_PORT = "COM5"
python -m pytest -q tests/test_board.py
Remove-Item Env:HID_BRIDGE_PORT
```

1. In USB mode, check target enumeration and wait for `STATUS` to report ready. Observe key press and release, mouse movement, and click press and release.
2. Switch to BLE. With no BLE host connected, verify that `STATUS` reports waiting and an input command returns `ERR HID_SEND`.
3. After pairing, repeat the keyboard and mouse checks from step 1. Confirm that the input arrives over BLE.
4. Switch back to USB, then back to BLE. Check reconnection with the saved pairing. Record the target OS and pairing flow if you switch hosts or pair again.
5. Send out-of-range values, oversized frames, and invalid commands. Check that a subsequent `PING` or `STATUS` succeeds.
6. Use a dedicated test UI and follow the [coordinate-gesture verification steps](gestures.en.md#verify-the-target).
7. If the test uses Android navigation or volume controls, check `ANDROID_STATUS` and verify the UI or audio response to each required [system key](android-keys.en.md) on each transport.

A serial acknowledgement, the pairing state, and events observed in the target application are separate evidence. Repeat the tests on the actual head unit or bench.

## Troubleshoot serial and HID connections

- If the serial device is listed but `PING` times out, check that the UART cable can carry data. Try a direct USB connection and reconnect in the client. If the operating system reports USB transfer errors, test the cable or port before changing the BLE pairing.
- If `PING` succeeds but `SCREEN_STATUS` returns `OK SCREEN_WAITING`, check the selected mode and the target's HID connection. Wait for the target to connect before sending gestures.
- If a command times out, check the target before repeating it. The action may have reached the target before the reply was lost.
