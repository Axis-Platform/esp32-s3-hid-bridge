"""ESP32-S3 HID Bridge 的 Python 串口客户端与命令行入口。"""

import argparse
import sys
from enum import Enum
from math import isfinite
from threading import Lock
from time import monotonic, perf_counter, sleep
from typing import Literal

from serial import Serial, SerialException

IDENTITY = "OK ESP32_HID_BRIDGE 1"
MAX_LINE = 63
MAX_COORDINATE = 32767
MAX_DURATION_MS = 5000
DRAG_HOLD_MS = 500


class BridgeError(Exception):
    """设备拒绝指令，或响应不符合协议。"""


class AndroidKey(str, Enum):
    HOME = "HOME"
    BACK = "BACK"
    RECENTS = "RECENTS"
    ALL_APPS = "ALL_APPS"
    VOLUME_UP = "VOLUME_UP"
    VOLUME_DOWN = "VOLUME_DOWN"
    VOLUME_MUTE = "VOLUME_MUTE"


class HidBridge:
    """用 with 语句保持独立 UART 会话。每条请求最多发送一次。"""

    def __init__(self, port: str, *, baud: int = 115200, timeout: float = 3, settle: float = 0.7):
        if baud <= 0 or not isfinite(timeout) or timeout <= 0 or not isfinite(settle) or settle < 0:
            raise ValueError("波特率和超时必须为正，启动等待不能为负")
        self._port = Serial(baudrate=baud, timeout=min(0.1, timeout), write_timeout=timeout)
        self._port.dtr = False
        self._port.rts = False
        self._port.port = port
        self._timeout = timeout
        self._settle = settle
        self._lock = Lock()

    def __enter__(self):
        self._port.open()
        try:
            # 部分开发板在打开串口时会自动复位。
            sleep(self._settle)
            self._port.reset_input_buffer()
            if self.send("PING") != IDENTITY:
                raise BridgeError("未收到预期的固件标识")
        except BaseException:
            self._port.close()
            raise
        return self

    def __exit__(self, *_):
        with self._lock:
            self._port.close()

    @property
    def is_open(self) -> bool:
        """串口连接是否仍可使用。"""
        return self._port.is_open

    def _read_reply(self, timeout: float) -> str:
        deadline = monotonic() + timeout
        pending = bytearray()
        while monotonic() < deadline:
            part = self._port.read_until(size=128 - len(pending))
            pending.extend(part)
            if pending.endswith(b"\n"):
                reply = pending.decode("ascii", errors="replace").rstrip("\r\n")
                pending.clear()
                if reply.startswith(("OK ", "ERR ")):
                    return reply
            elif len(pending) == 128:
                raise BridgeError("设备响应超过 128 字节")
        raise TimeoutError("设备回复超时。指令可能已执行，串口已关闭")

    def send(self, command: str, *, timeout: float | None = None) -> str:
        """发送一条 ASCII 指令。响应错误时抛出 BridgeError。"""
        if not isinstance(command, str) or not (
            command.isascii() and command.isprintable() and 1 <= len(command) <= MAX_LINE
        ):
            raise ValueError(f"指令必须为 1 到 {MAX_LINE} 个可打印 ASCII 字符")
        if timeout is not None and (not isfinite(timeout) or timeout <= 0):
            raise ValueError("回复超时必须为正")
        with self._lock:
            try:
                self._port.write(command.encode("ascii") + b"\n")
                reply = self._read_reply(self._timeout if timeout is None else timeout)
            except (TimeoutError, SerialException, BridgeError):
                self._port.close()
                raise
        if reply.startswith("ERR "):
            raise BridgeError(reply)
        return reply

    def set_mode(self, mode: str) -> None:
        mode = mode.upper()
        if mode not in ("USB", "BLE", "BLE_TOUCH"):
            raise ValueError("模式必须为 USB、BLE 或 BLE_TOUCH")
        self._expect(f"MODE {mode}", f"OK MODE {mode}")

    def is_ready(self) -> bool:
        reply = self.send("STATUS")
        if reply not in ("OK HID_READY", "OK HID_WAITING"):
            raise BridgeError(f"未知就绪状态 {reply!r}")
        return reply == "OK HID_READY"

    def key(self, usage: str | int, modifiers: int = 0) -> None:
        key = f"0x{usage:X}" if isinstance(usage, int) else usage.upper()
        if not key.isalnum():
            raise ValueError("按键必须为单个键名或 HID Usage ID")
        self._expect(f"KEY {key} {modifiers}", "OK HID_SENT")

    def android_ready(self) -> bool:
        """查询系统键报告通道是否就绪。"""
        reply = self.send("ANDROID_STATUS")
        if reply not in ("OK ANDROID_READY", "OK ANDROID_WAITING"):
            raise BridgeError(f"未知安卓系统键状态 {reply!r}")
        return reply == "OK ANDROID_READY"

    def android_key(self, key: AndroidKey | str) -> None:
        """发送一次安卓系统键按下和释放。"""
        if not isinstance(key, str):
            raise ValueError("安卓系统键须为 AndroidKey 或键名")
        try:
            key = AndroidKey(key.upper())
        except ValueError as exc:
            raise ValueError(f"未知安卓系统键 {key!r}") from exc
        self._expect(f"ANDROID {key.value}", "OK HID_SENT")

    def move(self, x: int, y: int) -> None:
        self._expect(f"MOVE {x} {y}", "OK HID_SENT")

    def click(self, button: str = "LEFT") -> None:
        button = button.upper()
        if button not in ("LEFT", "RIGHT", "MIDDLE"):
            raise ValueError("鼠标按键必须为 LEFT、RIGHT 或 MIDDLE")
        self._expect(f"CLICK {button}", "OK HID_SENT")

    def scroll(self, vertical: int, horizontal: int = 0) -> None:
        self._expect(f"SCROLL {vertical} {horizontal}", "OK HID_SENT")

    def release(self) -> None:
        self._expect("RELEASE", "OK HID_SENT")

    def screen(self, width: int, height: int) -> "ScreenControl":
        """为当前桥接会话创建屏幕像素坐标接口。"""
        return ScreenControl(self, width, height)

    def _expect(self, command: str, expected: str, *, duration_ms: int = 0) -> None:
        timeout = self._timeout + duration_ms / 1000 if duration_ms else None
        reply = self.send(command, timeout=timeout)
        if reply != expected:
            raise BridgeError(f"设备回复与预期不符 {reply!r}")


def _integer(value: object) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


class ScreenControl:
    """使用目标显示面的像素坐标，从左上角 (0, 0) 开始。"""

    def __init__(self, bridge: HidBridge, width: int, height: int):
        if any(not _integer(size) or size < 1 for size in (width, height)):
            raise ValueError("屏幕宽和高必须为正整数")
        self._bridge = bridge
        self._width = width
        self._height = height

    def get_screen_size(self) -> dict[str, int]:
        """返回调用方配置的显示尺寸。"""
        return {"width": self._width, "height": self._height}

    def is_ready(self) -> bool:
        reply = self._bridge.send("SCREEN_STATUS")
        if reply not in ("OK SCREEN_READY", "OK SCREEN_WAITING"):
            raise BridgeError(f"未知坐标通道状态 {reply!r}")
        return reply == "OK SCREEN_READY"

    def supports_touch_stream(self) -> bool:
        """探测流式触控，允许继续使用旧版桥接固件。"""
        try:
            return self._bridge.send("TOUCH_STREAM") == "OK TOUCH_STREAM"
        except BridgeError as exc:
            if str(exc) in ("ERR COMMAND", "ERR ARGUMENT", "ERR MODE"):
                return False
            raise

    def touch(self, phase: Literal["down", "move", "up"], x: int, y: int) -> None:
        """发送单触点阶段。静止时可用当前位置的 move 续期。"""
        if phase not in ("down", "move", "up"):
            raise ValueError("触点阶段必须为 down、move 或 up")
        self._run("TOUCH_" + phase.upper(), ((x, y),))

    def point(self, x: int, y: int) -> None:
        """只移动指针，可用于检查目标是否正确解释坐标。"""
        self._run("POINT", ((x, y),))

    def tap(self, x: int, y: int) -> dict[str, float]:
        """单击，返回本机性能计数器上的串口确认时刻。"""
        self._run("TAP", ((x, y),))
        return {"value": perf_counter()}

    def double_tap(self, x: int, y: int) -> None:
        self._run("DOUBLE_TAP", ((x, y),))

    def long_press(self, x: int, y: int, duration_ms: int = 1000) -> None:
        self._run("LONG_PRESS", ((x, y),), duration_ms)

    def swipe(self, x1: int, y1: int, x2: int, y2: int, duration_ms: int = 500) -> None:
        self._run("SWIPE", ((x1, y1), (x2, y2)), duration_ms)

    def drag(self, x1: int, y1: int, x2: int, y2: int, duration_ms: int = 1000) -> None:
        self._run("DRAG", ((x1, y1), (x2, y2)), duration_ms)

    def pinch(
        self,
        first_start_x: int,
        first_start_y: int,
        first_end_x: int,
        first_end_y: int,
        second_start_x: int,
        second_start_y: int,
        second_end_x: int,
        second_end_y: int,
        duration_ms: int = 500,
    ) -> None:
        """同步移动两枚触点。起点和终点分别需要两个不同的坐标。"""
        if (first_start_x, first_start_y) == (second_start_x, second_start_y) or (
            first_end_x,
            first_end_y,
        ) == (second_end_x, second_end_y):
            raise ValueError("双指缩放的同帧触点不能重合")
        self._run(
            "PINCH",
            (
                (first_start_x, first_start_y),
                (first_end_x, first_end_y),
                (second_start_x, second_start_y),
                (second_end_x, second_end_y),
            ),
            duration_ms,
        )

    def _run(
        self, verb: str, points: tuple[tuple[int, int], ...], duration_ms: int | None = None
    ) -> None:
        if verb in ("LONG_PRESS", "SWIPE", "DRAG", "PINCH"):
            minimum = DRAG_HOLD_MS + 1 if verb == "DRAG" else 1
            if not _integer(duration_ms) or not minimum <= duration_ms <= MAX_DURATION_MS:
                raise ValueError(f"时长必须为 {minimum} 到 {MAX_DURATION_MS} ms 的整数")
        arguments = [verb]
        for x, y in points:
            arguments.extend(
                (str(self._axis(x, self._width, "X")), str(self._axis(y, self._height, "Y")))
            )
        if duration_ms is not None:
            arguments.append(str(duration_ms))
        self._bridge._expect(" ".join(arguments), "OK HID_SENT", duration_ms=duration_ms or 0)

    @staticmethod
    def _axis(value: int, size: int, name: str) -> int:
        if not _integer(value) or not 0 <= value < size:
            raise ValueError(f"{name} 坐标必须为 0 到 {size - 1} 的整数像素")
        if size == 1:
            return 0
        maximum = size - 1
        return (value * MAX_COORDINATE + maximum // 2) // maximum


def _send_cli(bridge: HidBridge, screen: ScreenControl | None, command: str) -> str:
    if screen is not None:
        words = command.split(" ")
        verb, *args = tuple(word for word in words if word) or ("",)
        gesture = {
            "POINT": screen.point,
            "TAP": screen.tap,
            "DOUBLE_TAP": screen.double_tap,
            "LONG_PRESS": screen.long_press,
            "SWIPE": screen.swipe,
            "DRAG": screen.drag,
            "PINCH": screen.pinch,
        }.get(verb)
        phase = {"TOUCH_DOWN": "down", "TOUCH_MOVE": "move", "TOUCH_UP": "up"}.get(verb)
        if gesture is not None or phase is not None:
            try:
                if not command.isascii() or not command.isprintable():
                    raise ValueError("坐标指令必须使用可打印 ASCII 字符")
                parameters = [int(value, 10) for value in args]
                if phase is not None:
                    screen.touch(phase, *parameters)
                elif gesture is not None:
                    gesture(*parameters)
            except TypeError as exc:
                raise ValueError(f"{verb} 参数数量不正确，见 docs/protocol.md") from exc
            return "OK HID_SENT"
    return bridge.send(command)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="UART 设备路径，例如 COM5 或 /dev/cu.usbserial-xxxx")
    parser.add_argument("command", nargs="?", help="单条指令。省略时逐行读取标准输入")
    parser.add_argument("--baud", type=int, default=115200, help="UART 波特率")
    parser.add_argument("--timeout", type=float, default=3, help="回复超时秒数")
    parser.add_argument("--settle", type=float, default=0.7, help="打开串口后的等待秒数")
    parser.add_argument(
        "--screen",
        type=int,
        nargs=2,
        metavar=("WIDTH", "HEIGHT"),
        help="坐标手势所用的屏幕像素尺寸",
    )
    args = parser.parse_args()
    interactive = args.command is None
    try:
        with HidBridge(
            args.port, baud=args.baud, timeout=args.timeout, settle=args.settle
        ) as bridge:
            screen = bridge.screen(*args.screen) if args.screen else None
            for line in sys.stdin if interactive else (args.command,):
                command = line.rstrip("\r\n")
                if interactive and not command:
                    continue
                try:
                    print(_send_cli(bridge, screen, command), flush=True)
                except (BridgeError, ValueError) as exc:
                    if not interactive or not bridge.is_open:
                        raise
                    print(exc, file=sys.stderr, flush=True)
    except (SerialException, TimeoutError, BridgeError, ValueError) as exc:
        parser.exit(1, f"{exc}\n")
    except KeyboardInterrupt:
        parser.exit(130)


if __name__ == "__main__":
    main()
