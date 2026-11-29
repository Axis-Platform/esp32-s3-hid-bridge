# ESP32-S3 HID Bridge

简体中文 · [English](README.en.md)

面向智能座舱的人机界面（HMI）测试工具。测试电脑通过串口控制 ESP32-S3，由开发板向车机发送 USB 键鼠、低功耗蓝牙（BLE）键鼠或 BLE 触屏输入。可用于重复执行菜单导航、列表滚动和文本输入。提供命令行、Python 客户端和公开串口协议。

## 选开发板

本仓库的固件直接支持 **ESP32-S3**。首次使用建议选同时带 USB 转 UART 和原生 USB/OTG 数据口的 ESP32-S3 开发板。只测蓝牙时，控制电脑接 UART 即可。已有普通 ESP32、ESP32-C3/C6 或 ESP32-S2 的用户，需要更换为 S3，或按所需输出模式移植固件。 [其他型号的可用方案](docs/setup-and-testing.md#开发板兼容性)

## 使用前先验证车机

- **USB**：选支持 USB 主机模式和 HID 的车机数据口。先插已知可用的有线鼠标，确认能在目标界面移动指针、点击和滚动。
- **蓝牙**：用明确支持 BLE HID（HID over GATT）的鼠标做基线，验证车机能发现、配对并接收实际输入。电话、音乐或通过 2.4 GHz USB 接收器工作的鼠标都不能证明 BLE HID 可用。
- **坐标与观测**：鼠标模式用 `POINT` 验证绝对定位。触屏模式用可见测试控件验证触点落位。两个模式都需逐项验收目标应用的手势响应。使用相机或经授权的采集链路单独观测车机画面和声音。

在驻车状态或台架上使用。 [车机兼容性检查与测试流程](docs/cockpit-testing.md)

## 接线

控制电脑接开发板的 USB 转 UART 口。目标设备按所选模式连接。

| 模式 | 模式指令 | 目标设备的连接方式 |
| --- | --- | --- |
| USB 键鼠 | `MODE USB` | 接开发板的原生 USB/OTG 口 |
| BLE 键鼠 | `MODE BLE` | 配对 **ESP32 HID Bridge** |
| BLE 触屏 | `MODE BLE_TOUCH` | 配对 **ESP32 HID Touch** |

有线模式需要带原生 USB 数据口的 ESP32-S3 开发板。原生 USB/OTG 和 USB 转 UART 是两个独立端口，均需使用可传输数据的线缆。无线模式只需控制电脑侧的 UART 连线，目标设备需支持 BLE HID（HID over GATT）。

## 从源码烧录

先克隆仓库。若要维护自己的修改，可先在 GitHub Fork，再克隆自己的副本。

```bash
git clone https://github.com/Axis-Platform/esp32-s3-hid-bridge.git
cd esp32-s3-hid-bridge
```

以下命令在 Bash 中执行，使用 Arduino CLI 和 Arduino ESP32 核心 **4.0.0**。Windows 用户也可按下文使用 Arduino IDE。首次写入前按需备份开发板原有闪存。以下以 16 MB Flash 为例，其他板子按实际容量调整 `FlashSize`。把 `port` 换成开发板的 USB 转 UART 端口，先关闭占用它的串口工具。 [安装 Arduino CLI](https://docs.arduino.cc/arduino-cli/installation)

```bash
esp32_index=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$esp32_index"
arduino-cli core install esp32:esp32@4.0.0 --additional-urls "$esp32_index"
arduino-cli board list

board='esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,UploadSpeed=460800'
port='<UART 设备路径>'
arduino-cli compile --fqbn "$board" --build-path build firmware/hid_bridge
arduino-cli upload --fqbn "$board" --input-dir build --port "$port" firmware/hid_bridge
```

也可以用 Arduino IDE。按 Espressif 的安装指南添加板卡索引，在开发板管理器安装 **esp32 by Espressif Systems 4.0.0**。打开 `firmware/hid_bridge/hid_bridge.ino`，选择 **ESP32S3 Dev Module**。将 **USB Mode** 设为 **USB-OTG (TinyUSB)**、**USB CDC On Boot** 设为 **Disabled**，**Flash Size** 设为实物容量。选择 USB 转 UART 端口后上传。 [Arduino ESP32 安装指南](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html)

## 发送输入

安装 Python 3.10 或以上版本。在仓库根目录安装依赖，再查看串口列表。

```bash
python -m pip install -r requirements.txt
python -m serial.tools.list_ports -v
```

在 macOS 或 Linux 中，将示例路径换成列表中的 USB 转 UART 端口。Linux 上常见端口为 `/dev/ttyUSB0`。

```bash
port='/dev/cu.usbserial-example'
python send_command.py "$port"
```

在 Windows PowerShell 中，将 `COM5` 换成实际端口。

```powershell
$port = 'COM5'
python send_command.py "$port"
```

在打开的会话中先输入 `PING`。收到 `OK ESP32_HID_BRIDGE 1` 即可继续。后续指令也在同一会话中逐行输入。USB 是默认模式。测试蓝牙键鼠时，先输入 `MODE BLE`，保持会话打开，在目标设备上完成配对，等 `STATUS` 返回 `OK HID_READY` 后再发键鼠指令。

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

车机需能识别 BLE HID 触屏，并将触点路由到目标显示屏。此模式支持单指触屏手势、键盘和系统键。固件 0.5.0 起支持双指缩放，0.6.0 起支持实时按下、移动和抬起。切换 BLE 模式或升级到 HID 报告结构有变化的固件后，请在目标端忘记旧设备并重新配对。 [触屏配置与坐标验收](docs/gestures.md#ble-触屏)

## 按屏幕坐标操作

座舱自动化可使用 `tap`、`double_tap`、`long_press`、`swipe` 和 `drag`。传入目标屏的实际逻辑尺寸，坐标从左上角 `(0, 0)` 起算，右下角为 `(width-1, height-1)`。先退出占用串口的旧会话，再用上文设置的端口启动带屏幕尺寸的会话。将 `1920 1080` 换成目标屏的逻辑宽高。

```bash
python send_command.py "$port" --screen 1920 1080
```

打开安全测试页，在新会话里输入所需的模式指令。使用触屏时发 `MODE BLE_TOUCH`，在目标端配对 **ESP32 HID Touch**。其他模式参照 [接线与模式](#接线)。

发送 `SCREEN_STATUS`，等到 `OK SCREEN_READY` 后验证落点。键鼠模式用 `POINT 960 540` 观察指针位置。触屏模式用 `TAP 960 540` 点击该位置的可见测试控件，观察实际响应。再选几个相隔较远的点核对映射，确认后逐项试用下列手势。坐标按测试控件的位置调整。

```text
TAP 960 540
DOUBLE_TAP 960 540
LONG_PRESS 960 540 800
SWIPE 1400 540 500 540 300
DRAG 500 540 1100 540 1000
```

鼠标模式的手势由绝对位置和鼠标左键实现，适用于接收该类 HID 输入的界面。应用对鼠标长按、拖动和触摸手势的处理可能不同。 [坐标约定和手势时序](docs/gestures.md)

## Python 接口

以下示例使用 USB 键鼠。请替换串口路径和屏幕尺寸，并先在目标界面用 `POINT` 确认落点。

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
