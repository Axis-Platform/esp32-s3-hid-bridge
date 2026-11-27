# Android system keys

[简体中文](android-keys.md) · English

System keys use HID Consumer Control reports over USB or BLE. The command names and Python API distinguish the system home screen, recent apps, and all apps. Regular `KEY HOME` sends the keyboard-page Home key, which apps commonly use for text navigation.

## Serial and CLI

Connect to the target using the [configuration and pairing guide](setup-and-testing.en.md), then enter the commands in one persistent serial session:

```text
ANDROID_STATUS
```

Once the channel reports `OK ANDROID_READY`, send one key at a time.

```text
ANDROID HOME
ANDROID BACK
ANDROID ALL_APPS
```

`ANDROID_STATUS` returns `OK ANDROID_READY` or `OK ANDROID_WAITING`. In USB, readiness means that the shared USB HID endpoint can accept a report. In BLE, readiness means that the single encrypted peer has subscribed to system-key reports. `OK HID_SENT` acknowledges report transport. Check the UI to confirm the system action.

| Key | Intended action | Consumer Usage |
| --- | --- | --- |
| `HOME` | Open the system home screen | `0x0223` |
| `BACK` | System Back | `0x0224` |
| `RECENTS` | Open the recent apps view | `0x029F` |
| `ALL_APPS` | Open the all apps list | `0x01A2` |
| `VOLUME_UP` | Increase volume | `0x00E9` |
| `VOLUME_DOWN` | Decrease volume | `0x00EA` |
| `VOLUME_MUTE` | Toggle mute | `0x00E2` |

## Python API

```python
from esp32_hid_bridge import AndroidKey, HidBridge

with HidBridge("/dev/cu.usbserial-example") as bridge:
    bridge.set_mode("USB")
    if bridge.android_ready():
        bridge.android_key(AndroidKey.HOME)
        bridge.android_key("back")
```

`android_key()` accepts an enum member or a case-insensitive name. Each call sends one press and release as a single serial command. Raw serial names use uppercase. Keep one `with` session open for a sequence.

## Target compatibility

System handling depends on the Android version, vendor key layout, and launcher. Older Android versions may lack a `RECENTS` mapping. The firmware sends `0x01A2` for `ALL_APPS`. AOSP includes a fallback mapping for that Usage, and the launcher determines whether an app list opens. Check volume changes on the audio stream used in the test. [Android key codes](https://developer.android.com/reference/android/view/KeyEvent) · [AOSP generic key layout](https://android.googlesource.com/platform/frameworks/base.git/%2B/refs/heads/main/data/keyboards/Generic.kl)

After upgrading from earlier firmware, forget the bridge in the target's Bluetooth settings and pair again so the target reads the updated HID report descriptor.
