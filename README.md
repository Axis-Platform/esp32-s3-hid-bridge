# ESP32-S3 HID Bridge

简体中文 · [English](README.en.md)

面向智能座舱的人机界面（HMI）测试工具。测试电脑通过串口控制 ESP32-S3，由开发板向车机发送 USB 或低功耗蓝牙（BLE）键鼠输入。可用于重复执行菜单导航、列表滚动和文本输入。提供命令行、Python 客户端和公开串口协议。

## 使用前先验证车机

- **USB**：选支持 USB 主机模式和 HID 的车机数据口。先插已知可用的有线鼠标，确认能在目标界面移动指针、点击和滚动。
- **蓝牙**：用明确支持 BLE HID（HID over GATT）的鼠标做基线，验证车机能发现、配对并接收实际输入。电话、音乐或通过 2.4 GHz USB 接收器工作的鼠标都不能证明 BLE HID 可用。
- **坐标与观测**：普通鼠标通过后，用开发板的 `POINT` 验证绝对定位，再逐项验收手势。使用相机或经授权的采集链路单独观测车机画面和声音。

在驻车状态或台架上使用。 [车机兼容性检查与测试流程](docs/cockpit-testing.md)

## 接线

| 模式 | 控制电脑 | 接收键鼠的目标设备 |
| --- | --- | --- |
| USB | 接开发板的 USB 转 UART 口 | 接开发板的原生 USB/OTG 口 |
| BLE | 接开发板的 USB 转 UART 口 | 从蓝牙设置配对 **ESP32 HID Bridge** |

有线模式需要带原生 USB 数据口的 ESP32-S3 开发板。原生 USB/OTG 和 USB 转 UART 是两个独立端口，均需使用可传输数据的线缆。无线模式只需控制电脑侧的 UART 连线，目标设备需支持 BLE HID（HID over GATT）。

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

单独查询状态时，可执行 `python send_command.py "$port" STATUS`。部分 USB 转 UART 芯片在打开端口时会重启开发板，重启恢复固件配置的默认模式。持续控制时请保持同一个会话。POSIX 下按 Ctrl+D 退出，Windows 下可按 Ctrl+Z 后回车。

如果控制电脑也是目标设备，请把输入焦点放在可接收测试按键的窗口，并让点击落在该窗口的测试区域。

## 蓝牙触屏模式

选择 `MODE BLE_TOUCH` 后配对 **ESP32 HID Touch**，等待 `SCREEN_STATUS` 返回 `OK SCREEN_READY`。此模式支持单指触屏手势、键盘和系统键。固件 0.5.0 起支持双指缩放，0.6.0 起支持实时按下、移动和抬起。使用蓝牙鼠标时选择 `MODE BLE`。切换 BLE 模式或升级到 HID 报告结构有变化的固件后，请在目标端忘记旧设备并重新配对。[触屏配置与坐标验收](docs/gestures.md#ble-触屏)

## 按屏幕坐标操作

座舱自动化可使用 `tap`、`double_tap`、`long_press`、`swipe` 和 `drag`。传入目标屏的实际逻辑尺寸，坐标从左上角 `(0, 0)` 起算，右下角为 `(width-1, height-1)`。用下列命令启动带屏幕尺寸的会话。若上一节的会话仍占用串口，先退出。需要 BLE 时，在新会话中发送 `MODE BLE`，等待目标重新连上或配对。

```bash
python send_command.py "$port" --screen 1920 1080
```

```text
SCREEN_STATUS
```

等到 `OK SCREEN_READY` 后发送 `POINT 960 540`。在目标屏确认落点，再逐项尝试以下手势。

```text
TAP 960 540
DOUBLE_TAP 960 540
LONG_PRESS 960 540 800
SWIPE 1400 540 500 540 300
DRAG 500 540 1100 540 1000
```

鼠标模式的手势由绝对位置和鼠标左键实现，适用于接收该类 HID 输入的界面。应用对鼠标长按、拖动和触摸手势的处理可能不同。 [坐标约定和手势时序](docs/gestures.md)

## Python 接口

先用 `POINT` 确认目标显示屏和坐标映射，再运行以下示例。

```python
from esp32_hid_bridge import HidBridge

with HidBridge("/dev/cu.usbserial-example", timeout=5) as bridge:
    bridge.set_mode("USB")
    screen = bridge.screen(1920, 1080)
    if screen.is_ready():
        screen.point(960, 540)
        screen.tap(960, 540)
        screen.swipe(1400, 540, 500, 540, duration_ms=300)
```

可配置波特率、回复超时和启动等待。自动化调用请从一次 `with` 会话发送多条指令。更多配置、BLE 配对、故障排查和接口细节见下列文档。

- [配置、配对和真机验收](docs/setup-and-testing.md)
- [串口协议与 Python API](docs/protocol.md)
- [安卓系统键与 Python 接口](docs/android-keys.md)
- [Apache License 2.0](LICENSE)

## 关于元麦数智

元麦数智专注于工业自动化测试领域，致力于用 AI 技术革新测试方式，让测试工程师专注测试本身。 [元麦数智官网](https://www.yuanmai.net/)

在微信中搜索公众号「元麦数智」。
