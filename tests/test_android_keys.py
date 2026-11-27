from unittest.mock import MagicMock, call

import pytest
from serial import Serial

import esp32_hid_bridge
from esp32_hid_bridge import IDENTITY, AndroidKey, BridgeError, HidBridge


@pytest.fixture
def port(monkeypatch):
    port = MagicMock(spec=Serial)
    port.is_open = True
    monkeypatch.setattr(esp32_hid_bridge, "Serial", MagicMock(return_value=port))
    return port


def test_android_keys_use_the_system_channel(port):
    port.read_until.side_effect = [
        IDENTITY.encode() + b"\n",
        b"OK ANDROID_WAITING\n",
        b"OK ANDROID_READY\n",
        *([b"OK HID_SENT\n"] * 8),
    ]
    with HidBridge("test", settle=0) as bridge:
        assert not bridge.android_ready()
        assert bridge.android_ready()
        for key in AndroidKey:
            bridge.android_key(key)
        bridge.key("HOME")

    assert port.write.call_args_list == [
        call(b"PING\n"),
        call(b"ANDROID_STATUS\n"),
        call(b"ANDROID_STATUS\n"),
        call(b"ANDROID HOME\n"),
        call(b"ANDROID BACK\n"),
        call(b"ANDROID RECENTS\n"),
        call(b"ANDROID ALL_APPS\n"),
        call(b"ANDROID VOLUME_UP\n"),
        call(b"ANDROID VOLUME_DOWN\n"),
        call(b"ANDROID VOLUME_MUTE\n"),
        call(b"KEY HOME 0\n"),
    ]


@pytest.mark.parametrize("key", ["home\n", "HOME VOLUME_UP", "", "0x0223", 3, None])
def test_invalid_system_keys_are_rejected_locally(port, key):
    with pytest.raises(ValueError):
        HidBridge("test").android_key(key)
    port.write.assert_not_called()


def test_lowercase_alias_and_report_failure(port):
    port.read_until.return_value = b"ERR HID_SEND\n"
    with pytest.raises(BridgeError, match="ERR HID_SEND"):
        HidBridge("test").android_key("back")
    port.write.assert_called_once_with(b"ANDROID BACK\n")


def test_unknown_readiness_reply_is_an_error(port):
    port.read_until.return_value = b"OK HID_READY\n"
    with pytest.raises(BridgeError, match="未知安卓系统键状态"):
        HidBridge("test").android_ready()
