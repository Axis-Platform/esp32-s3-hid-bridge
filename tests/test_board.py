"""通过串口对已烧录的开发板执行无键鼠输入的验证。"""

import os

import pytest

from esp32_hid_bridge import IDENTITY, BridgeError, HidBridge

PORT = os.getenv("HID_BRIDGE_PORT")


@pytest.mark.skipif(not PORT, reason="设置 HID_BRIDGE_PORT 以启用 ESP32-S3 真机测试")
def test_modes_validation_and_recovery():
    baud = int(os.getenv("HID_BRIDGE_BAUD", "115200"))
    with HidBridge(PORT, baud=baud, timeout=8) as bridge:
        initial_mode = bridge.send("INFO").split()[-1]
        try:
            for mode in ("USB", "BLE", "BLE_TOUCH", "BLE", "USB", "BLE_TOUCH"):
                bridge.set_mode(mode)
                bridge.set_mode(mode)
                assert bridge.send("INFO") == f"OK MODE {mode}"
                assert bridge.send("STATUS") in ("OK HID_READY", "OK HID_WAITING")
                assert bridge.send("SCREEN_STATUS") in ("OK SCREEN_READY", "OK SCREEN_WAITING")
                assert bridge.send("ANDROID_STATUS") in ("OK ANDROID_READY", "OK ANDROID_WAITING")

            for command in ("MOVE 1 1", "CLICK LEFT", "SCROLL 1", "POINT 0 0"):
                with pytest.raises(BridgeError, match="ERR MODE"):
                    bridge.send(command)

            for command, error in [
                ("MOVE 128 0", "ERR RANGE"),
                ("KEY A 256", "ERR RANGE"),
                ("CLICK LEFT NOW", "ERR ARGUMENT"),
                ("TAP 32768 0", "ERR RANGE"),
                ("SWIPE 1 2 3", "ERR ARGUMENT"),
                ("DRAG 1 2 3 4 500", "ERR RANGE"),
                ("PINCH 0 0 1 1 0 0 2 2", "ERR RANGE"),
                ("ANDROID HOME EXTRA", "ERR ARGUMENT"),
                ("ANDROID 0x0223", "ERR ARGUMENT"),
                ("UNKNOWN", "ERR COMMAND"),
            ]:
                with pytest.raises(BridgeError, match=error):
                    bridge.send(command)
                assert bridge.send("PING") == IDENTITY
        finally:
            if bridge.is_open:
                bridge.set_mode(initial_mode)
