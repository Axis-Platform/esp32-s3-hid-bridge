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
            for mode in ("USB", "BLE", "USB", "BLE"):
                bridge.set_mode(mode)
                bridge.set_mode(mode)
                assert bridge.send("INFO") == f"OK MODE {mode}"
                assert bridge.send("STATUS") in ("OK HID_READY", "OK HID_WAITING")

            for command, error in [
                ("MOVE 128 0", "ERR RANGE"),
                ("KEY A 256", "ERR RANGE"),
                ("CLICK LEFT NOW", "ERR ARGUMENT"),
                ("UNKNOWN", "ERR COMMAND"),
            ]:
                with pytest.raises(BridgeError, match=error):
                    bridge.send(command)
                assert bridge.send("PING") == IDENTITY
        finally:
            if bridge.is_open:
                bridge.set_mode(initial_mode)
