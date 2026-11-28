import os
import select
import sys
import threading
from io import StringIO
from unittest.mock import MagicMock, call

import pytest
from serial import Serial

import esp32_hid_bridge
from esp32_hid_bridge import IDENTITY, BridgeError, HidBridge


@pytest.fixture
def mock_port(monkeypatch):
    port = MagicMock(spec=Serial)
    port.is_open = True
    monkeypatch.setattr(esp32_hid_bridge, "Serial", MagicMock(return_value=port))
    return port


def test_handshake_and_api(mock_port):
    mock_port.read_until.side_effect = [
        b"READY ESP32_HID_BRIDGE 1\r\n",
        IDENTITY.encode()[:5],
        IDENTITY.encode()[5:] + b"\n",
        b"OK MODE BLE\n",
        b"OK HID_WAITING\n",
        b"OK HID_READY\n",
        *([b"OK HID_SENT\n"] * 5),
    ]
    with HidBridge("test", baud=57600, settle=0) as bridge:
        bridge.set_mode("ble")
        assert not bridge.is_ready()
        assert bridge.is_ready()
        bridge.key(4, 2)
        bridge.move(-10, 10)
        bridge.click("right")
        bridge.scroll(-1, 2)
        bridge.release()

    assert mock_port.write.call_args_list == [
        call(b"PING\n"),
        call(b"MODE BLE\n"),
        call(b"STATUS\n"),
        call(b"STATUS\n"),
        call(b"KEY 0x4 2\n"),
        call(b"MOVE -10 10\n"),
        call(b"CLICK RIGHT\n"),
        call(b"SCROLL -1 2\n"),
        call(b"RELEASE\n"),
    ]
    assert mock_port.dtr is mock_port.rts is False
    mock_port.close.assert_called_once()


def test_rejects_wrong_device_and_closes(mock_port):
    mock_port.read_until.return_value = b"OK WRONG_DEVICE\n"
    with pytest.raises(BridgeError, match="固件标识"), HidBridge("test", settle=0):
        pass
    mock_port.write.assert_called_once_with(b"PING\n")
    mock_port.close.assert_called_once()


@pytest.mark.parametrize("command", ["", "PING\nCLICK", "按键", "X" * 64])
def test_command_framing(command, mock_port):
    with pytest.raises(ValueError):
        HidBridge("test").send(command)
    mock_port.write.assert_not_called()


def test_device_error_does_not_close_session(mock_port):
    mock_port.read_until.side_effect = [
        IDENTITY.encode() + b"\n",
        b"ERR HID_SEND\n",
        b"OK HID_READY\n",
    ]
    with HidBridge("test", settle=0) as bridge:
        with pytest.raises(BridgeError, match="ERR HID_SEND"):
            bridge.click()
        assert bridge.is_ready()
        mock_port.close.assert_not_called()


def test_timeout_closes_port_without_resending(mock_port):
    mock_port.read_until.return_value = b""
    client = HidBridge("test", timeout=0.005, settle=0)
    with pytest.raises(TimeoutError, match="可能已执行"):
        client.move(50, 0)
    mock_port.write.assert_called_once_with(b"MOVE 50 0\n")
    mock_port.close.assert_called_once()


def test_oversized_reply_closes_port(mock_port):
    mock_port.read_until.return_value = b"X" * 128
    with pytest.raises(BridgeError, match="128"):
        HidBridge("test").send("STATUS")
    mock_port.close.assert_called_once()


def test_interactive_reports_device_error_and_continues(mock_port, monkeypatch, capsys):
    mock_port.read_until.side_effect = [
        IDENTITY.encode() + b"\n",
        b"ERR RANGE\n",
        b"OK HID_READY\n",
    ]
    monkeypatch.setattr(sys, "argv", ["send_command", "test", "--settle", "0"])
    monkeypatch.setattr(sys, "stdin", StringIO("MOVE 128 0\nSTATUS\n"))

    esp32_hid_bridge.main()

    mock_port.open.assert_called_once()
    assert capsys.readouterr() == ("OK HID_READY\n", "ERR RANGE\n")


@pytest.mark.skipif(os.name != "posix", reason="需要 POSIX 伪终端")
def test_actual_serial_transport():
    import pty

    master, slave = pty.openpty()
    requests = []

    def peripheral():
        pending = b""
        for reply in (IDENTITY, "OK MODE BLE", "OK HID_SENT"):
            while b"\n" not in pending:
                if not select.select([master], [], [], 2)[0]:
                    return
                pending += os.read(master, 256)
            line, pending = pending.split(b"\n", 1)
            requests.append(line)
            os.write(master, reply.encode() + b"\n")

    thread = threading.Thread(target=peripheral)
    thread.start()
    try:
        with HidBridge(os.ttyname(slave), timeout=1, settle=0) as bridge:
            bridge.set_mode("BLE")
            bridge.move(20, 0)
        assert requests == [b"PING", b"MODE BLE", b"MOVE 20 0"]
    finally:
        thread.join(timeout=2.5)
        os.close(master)
        os.close(slave)


def test_ble_touch_mode(mock_port):
    mock_port.read_until.side_effect = [IDENTITY.encode() + b"\n", b"OK MODE BLE_TOUCH\n"]
    with HidBridge("test", settle=0) as bridge:
        bridge.set_mode("ble_touch")
    assert mock_port.write.call_args_list[-1] == call(b"MODE BLE_TOUCH\n")
