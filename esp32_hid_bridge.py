"""ESP32-S3 HID Bridge 的 Python 串口客户端与命令行入口。"""

import argparse
import sys
from math import isfinite
from threading import Lock
from time import monotonic, sleep

from serial import Serial, SerialException

IDENTITY = "OK ESP32_HID_BRIDGE 1"
MAX_LINE = 63


class BridgeError(Exception):
    """设备拒绝指令，或响应不符合协议。"""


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

    def _read_reply(self) -> str:
        deadline = monotonic() + self._timeout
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

    def send(self, command: str) -> str:
        """发送一条 ASCII 指令。响应错误时抛出 BridgeError。"""
        if not isinstance(command, str) or not (
            command.isascii() and command.isprintable() and 1 <= len(command) <= MAX_LINE
        ):
            raise ValueError(f"指令必须为 1 到 {MAX_LINE} 个可打印 ASCII 字符")
        with self._lock:
            try:
                self._port.write(command.encode("ascii") + b"\n")
                reply = self._read_reply()
            except (TimeoutError, SerialException, BridgeError):
                self._port.close()
                raise
        if reply.startswith("ERR "):
            raise BridgeError(reply)
        return reply

    def set_mode(self, mode: str) -> None:
        mode = mode.upper()
        if mode not in ("USB", "BLE"):
            raise ValueError("模式必须为 USB 或 BLE")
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

    def _expect(self, command: str, expected: str) -> None:
        reply = self.send(command)
        if reply != expected:
            raise BridgeError(f"设备回复与预期不符 {reply!r}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="UART 设备路径，例如 COM5 或 /dev/cu.usbserial-xxxx")
    parser.add_argument("command", nargs="?", help="单条指令。省略时逐行读取标准输入")
    parser.add_argument("--baud", type=int, default=115200, help="UART 波特率")
    parser.add_argument("--timeout", type=float, default=3, help="回复超时秒数")
    parser.add_argument("--settle", type=float, default=0.7, help="打开串口后的等待秒数")
    args = parser.parse_args()
    interactive = args.command is None
    try:
        with HidBridge(
            args.port, baud=args.baud, timeout=args.timeout, settle=args.settle
        ) as bridge:
            for line in sys.stdin if interactive else (args.command,):
                command = line.rstrip("\r\n")
                if interactive and not command:
                    continue
                try:
                    print(bridge.send(command), flush=True)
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
