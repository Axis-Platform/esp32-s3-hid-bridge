# ESP32-S3 HID Bridge

用 ESP32-S3 把串口指令转换成 USB 或低功耗蓝牙（BLE）键鼠事件。适合给设备台架发送可重复的输入。提供命令行、Python 客户端和公开的串口协议。

## 接线

| 模式 | 控制电脑 | 接收键鼠的目标设备 |
| --- | --- | --- |
| USB | 接开发板的 USB 转 UART 口 | 接开发板的原生 USB/OTG 口 |
| BLE | 接开发板的 USB 转 UART 口 | 从蓝牙设置配对 **ESP32 HID Bridge** |

有线模式需要带原生 USB 数据口的 ESP32-S3 开发板。原生 USB/OTG 和 USB 转 UART 是两个独立端口。无线模式需要目标设备支持 BLE HID（HID over GATT）。车机应在驻车状态或台架上验证。

## 从源码烧录

使用 Arduino CLI 和 Arduino ESP32 核心 **4.0.0**。首次写入前按需备份开发板原有闪存。以下以 16 MB Flash 为例，其他板子按实际容量调整 `FlashSize`。

```bash
esp32_index=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$esp32_index"
arduino-cli core install esp32:esp32@4.0.0 --additional-urls "$esp32_index"

board='esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,UploadSpeed=460800'
port='<UART 设备路径>'
arduino-cli compile --fqbn "$board" --build-path build firmware/hid_bridge
arduino-cli upload --fqbn "$board" --input-dir build --port "$port" firmware/hid_bridge
```

使用 Arduino IDE 时选择 ESP32S3 Dev Module，设置 **USB Mode → USB-OTG (TinyUSB)**、**USB CDC On Boot → Disabled**，烧录端口选择 USB 转 UART。

## 发送输入

安装 Python 3.10 或以上版本，从仓库根目录执行：

```bash
python -m pip install -r requirements.txt
python send_command.py "$port"
```

在同一个会话中逐行输入。USB 是默认模式。使用蓝牙时，先输入 `MODE BLE`，保持会话打开，在目标设备上完成配对，等 `STATUS` 返回 `OK HID_READY` 后再发键鼠指令。

```text
MODE BLE
STATUS
MOVE 40 0
CLICK LEFT
KEY ENTER
SCROLL -1
MODE USB
```

也可以用 `python -m pip install .` 安装本项目，然后执行 `esp32-hid-bridge "$port"`。


也可以单独查询状态，例如 `python send_command.py "$port" STATUS`。部分 USB 转 UART 芯片在打开端口时会重启开发板，重启恢复固件配置的默认模式。持续控制时请保持同一个会话。Posix 下按 Ctrl+D 退出，Windows 下可按 Ctrl+Z 后回车。

如果控制电脑也是目标设备，请把输入焦点放在可接收测试按键的窗口，并让点击落在该窗口的测试区域。

## Python 接口

```python
from esp32_hid_bridge import HidBridge

with HidBridge("/dev/cu.usbserial-example", timeout=5) as bridge:
    bridge.set_mode("USB")
    if bridge.is_ready():
        bridge.move(40, 0)
        bridge.click()
        bridge.key("ENTER")
```

可配置波特率、回复超时和启动等待。自动化调用请从一次 `with` 会话发送多条指令。更多配置、BLE 配对、故障排查和接口细节见下列文档。

- [配置、配对和真机验收](docs/setup-and-testing.md)
- [串口协议与 Python API](docs/protocol.md)
- [MIT 许可证](LICENSE)
