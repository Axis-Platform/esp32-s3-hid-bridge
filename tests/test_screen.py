import sys
from io import StringIO
from unittest.mock import MagicMock, call

import pytest
from serial import Serial

import esp32_hid_bridge
from esp32_hid_bridge import IDENTITY, BridgeError, HidBridge


@pytest.fixture
def port(monkeypatch):
    port = MagicMock(spec=Serial)
    port.is_open = True
    monkeypatch.setattr(esp32_hid_bridge, "Serial", MagicMock(return_value=port))
    return port


def test_axis_contract_and_coordinate_mapping(port, monkeypatch):
    port.read_until.side_effect = [
        IDENTITY.encode() + b"\n",
        b"OK SCREEN_WAITING\n",
        b"OK SCREEN_READY\n",
        *([b"OK HID_SENT\n"] * 7),
    ]
    monkeypatch.setattr(esp32_hid_bridge, "perf_counter", lambda: 51234.567)
    with HidBridge("test", settle=0) as bridge:
        screen = bridge.screen(101, 201)
        assert screen.get_screen_size() == {"width": 101, "height": 201}
        assert not screen.is_ready()
        assert screen.is_ready()
        screen.point(0, 200)
        assert screen.tap(50, 100) == {"value": 51234.567}
        screen.double_tap(100, 0)
        screen.long_press(0, 0)
        screen.swipe(0, 200, 100, 0)
        screen.drag(100, 0, 0, 200)
        screen.pinch(25, 100, 0, 100, 75, 100, 100, 100, 600)

    assert port.write.call_args_list == [
        call(b"PING\n"),
        call(b"SCREEN_STATUS\n"),
        call(b"SCREEN_STATUS\n"),
        call(b"POINT 0 32767\n"),
        call(b"TAP 16384 16384\n"),
        call(b"DOUBLE_TAP 32767 0\n"),
        call(b"LONG_PRESS 0 0 1000\n"),
        call(b"SWIPE 0 32767 32767 0 500\n"),
        call(b"DRAG 32767 0 0 32767 1000\n"),
        call(b"PINCH 8192 16384 0 16384 24575 16384 32767 16384 600\n"),
    ]


@pytest.mark.parametrize(
    ("method", "args"),
    [
        ("tap", (-1, 10)),
        ("tap", (100, 0)),
        ("double_tap", (0, 1.5)),
        ("double_tap", (0, True)),
        ("long_press", (10, 10, 0)),
        ("long_press", (0, 0, None)),
        ("long_press", (10, 10, 5001)),
        ("swipe", (10, 10, 10, 100)),
        ("drag", (1, 1, 2, 2, 500)),
        ("pinch", (1, 1, 0, 1, 1, 1, 3, 1)),
        ("pinch", (1, 1, 0, 1, 2, 1, 3, 1, 5001)),
    ],
)
def test_invalid_coordinates_and_time_never_send(port, method, args):
    screen = HidBridge("test").screen(100, 100)
    with pytest.raises(ValueError):
        getattr(screen, method)(*args)
    port.write.assert_not_called()


def test_timed_gesture_extends_only_its_own_timeout(port, monkeypatch):
    bridge = HidBridge("test", timeout=0.2)
    read = MagicMock(return_value="OK HID_SENT")
    monkeypatch.setattr(bridge, "_read_reply", read)
    bridge.screen(2, 1).long_press(1, 0, 5000)
    assert read.call_args == call(5.2)
    bridge.screen(2, 1).tap(0, 0)
    assert read.call_args == call(0.2)


def test_screen_failure_propagates(port):
    port.read_until.return_value = b"ERR HID_SEND\n"
    with pytest.raises(BridgeError, match="ERR HID_SEND"):
        HidBridge("test").screen(101, 201).swipe(0, 100, 50, 0)
    port.write.assert_called_once_with(b"SWIPE 0 16384 16384 0 500\n")


def test_cli_pixel_mode_preserves_raw_commands(port, monkeypatch, capsys):
    port.read_until.side_effect = [
        IDENTITY.encode() + b"\n",
        b"OK HID_READY\n",
        b"OK HID_SENT\n",
        b"OK HID_SENT\n",
    ]
    monkeypatch.setattr(
        sys, "argv", ["esp32-hid-bridge", "test", "--screen", "101", "201", "--settle", "0"]
    )
    monkeypatch.setattr(sys, "stdin", StringIO("STATUS\nTAP 50 100\nSWIPE 1 2\nDRAG 0 0 100 200\n"))
    esp32_hid_bridge.main()
    assert port.write.call_args_list == [
        call(b"PING\n"),
        call(b"STATUS\n"),
        call(b"TAP 16384 16384\n"),
        call(b"DRAG 0 0 32767 32767 1000\n"),
    ]
    output = capsys.readouterr()
    assert output.out.splitlines() == ["OK HID_READY", "OK HID_SENT", "OK HID_SENT"]
    assert "SWIPE 参数数量不正确" in output.err


def test_cli_pixel_mode_maps_stream_phases(port, monkeypatch, capsys):
    port.read_until.side_effect = [
        IDENTITY.encode() + b"\n",
        *([b"OK HID_SENT\n"] * 3),
    ]
    monkeypatch.setattr(
        sys, "argv", ["esp32-hid-bridge", "test", "--screen", "101", "201", "--settle", "0"]
    )
    commands = "TOUCH_DOWN 50 100\nTOUCH_MOVE 100 50\nTOUCH_UP 100 50\n"
    monkeypatch.setattr(sys, "stdin", StringIO(commands))
    esp32_hid_bridge.main()
    assert port.write.call_args_list[-3:] == [
        call(b"TOUCH_DOWN 16384 16384\n"),
        call(b"TOUCH_MOVE 32767 8192\n"),
        call(b"TOUCH_UP 32767 8192\n"),
    ]
    assert capsys.readouterr().out.splitlines() == ["OK HID_SENT"] * 3


def test_stream_probe_falls_back_and_encodes_phases(port):
    port.read_until.side_effect = [
        b"ERR COMMAND\n",
        b"OK TOUCH_STREAM\n",
        *([b"OK HID_SENT\n"] * 3),
    ]
    screen = HidBridge("test").screen(3, 3)
    assert not screen.supports_touch_stream()
    assert screen.supports_touch_stream()
    for phase in ("down", "move", "up"):
        screen.touch(phase, 1, 2)
    assert port.write.call_args_list[-3:] == [
        call(b"TOUCH_DOWN 16384 32767\n"),
        call(b"TOUCH_MOVE 16384 32767\n"),
        call(b"TOUCH_UP 16384 32767\n"),
    ]
