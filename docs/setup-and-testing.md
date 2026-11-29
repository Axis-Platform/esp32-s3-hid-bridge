# 配置、配对和验收

简体中文 · [English](setup-and-testing.en.md)

车机首接请先按 [座舱兼容性检查](cockpit-testing.md) 验证端口、BLE HID 和目标应用响应。

## 开发板兼容性

先在模组丝印或开发板规格页确认芯片型号。本仓库的烧录步骤和固件面向 ESP32-S3。选择其他芯片时，需要按其外设能力移植并验证固件。切换 Arduino 板型或刷入 S3 的二进制文件无法完成移植。

| 芯片 | 硬件能力 | 使用本项目的方式 |
| --- | --- | --- |
| ESP32-S3 | BLE 和原生 USB OTG | 按 README 刷写。USB 模式要从板上引出原生 USB 数据口。控制侧使用板载 USB 转 UART，或按板卡说明用外置 USB 转 UART 接 UART0 |
| 普通 ESP32（如 ESP32-WROOM-32） | 支持 BLE，无原生 USB OTG | 可移植仅 BLE 的固件。需要 USB 键鼠时，换用 S3 或另行增加 USB HID 硬件 |
| ESP32-C3 / ESP32-C6 | 支持 BLE，内置 USB Serial/JTAG 为固定功能 | 可移植仅 BLE 的固件。内置 USB Serial/JTAG 口不能作为 USB 键鼠 |
| ESP32-S2 | 有原生 USB OTG，无片上 BLE | 可移植仅 USB 的固件。需要 BLE 时建议改用 S3 |

只想尽快跑通示例时，选 ESP32-S3。若自行移植，保留本项目的 [串口协议](protocol.md) 和握手响应，即可复用 Python 客户端。移植后要验证目标车机的配对、就绪状态及实际输入。 [Espressif 芯片对照](https://docs.espressif.com/projects/esp-idf/en/v5.0/esp32s3/hw-reference/chip-series-comparison.html) · [ESP32-C6 USB Serial/JTAG](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/api-guides/usb-serial-jtag-console.html)

## 固件配置

编辑 `firmware/hid_bridge/bridge_config.h` 后重新编译。

| 配置 | 默认值 | 作用 |
| --- | --- | --- |
| `uartBaud` | `115200` | 串口波特率，客户端 `--baud` 必须一致 |
| `uartRx` / `uartTx` | `-1` | 沿用板型定义的 UART0 引脚，也可指定实际 GPIO |
| `usbName` | `ESP32-S3 HID Bridge` | USB 产品名 |
| `bleName` | `ESP32 HID Bridge` | BLE 键鼠广播名，建议使用简短 ASCII 名称 |
| `bleTouchName` | `ESP32 HID Touch` | BLE 触屏广播名，建议使用简短 ASCII 名称 |
| `bootInBleMode` | `false` | 上电默认 USB，设为 `true` 则尝试启动 BLE 键鼠模式 |
| `tapMilliseconds` | `30` | `KEY`、`CLICK`、`ANDROID` 及 `TAP`、`DOUBLE_TAP` 每次单击的按下与释放间隔 |

客户端可使用 `--baud`、`--timeout`、`--settle`，分别配置波特率、响应超时和打开串口后的等待时间。用 pySerial 枚举端口：

```bash
python -m serial.tools.list_ports -v
```

## BLE 配对与切换

1. 电脑用 UART 连接开发板，并打开持续控制会话。
2. 测试键鼠时，发送 `MODE BLE`，从目标设备配对 **ESP32 HID Bridge**。测试触屏时，发送 `MODE BLE_TOUCH`，配对 **ESP32 HID Touch**。
3. 在 UART 会话中检查就绪状态。键鼠用 `STATUS`，等待 `OK HID_READY`。触屏用 `SCREEN_STATUS`，等待 `OK SCREEN_READY`。
4. 收到 `OK MODE USB` 后，BLE 已停止，当前主机已断开。再次选择 BLE 会恢复广播。主机可能使用已有配对自动重连。

BLE 使用带绑定的加密 Just Works 配对。在受控测试环境配对，避免附近其他主机抢先连接。USB/OTG 口在 BLE 模式仍可被枚举，键鼠报告只发往所选模式。

如果目标发现了桥接设备但无法就绪，确认目标支持 BLE HID 和报告协议。遇到旧配对或缓存时，可在目标蓝牙设置中忽略该设备，再发 `MODE USB`，重新选择所需的 BLE 模式并配对。打开串口可能使开发板重启，恢复默认模式。如果客户端发送 `PING` 时固件仍在启动，可提高 `--settle`。执行一组测试动作时，保持同一个串口会话。

## 自动化测试

从仓库根目录运行 Python 客户端测试。最后四条命令使用 POSIX shell 和 C++17 编译器。

```bash
python -m pip install -r requirements.txt pytest ruff
python -m pytest -q
ruff check .
ruff format --check .
c++ -std=c++17 -Wall -Wextra -Werror -pedantic firmware/hid_bridge/protocol.cpp tests/test_protocol.cpp -o /tmp/hid-protocol-test
/tmp/hid-protocol-test
c++ -std=c++17 -Wall -Wextra -Werror -pedantic firmware/hid_bridge/screen_gestures.cpp tests/test_gestures.cpp -o /tmp/hid-gesture-test
/tmp/hid-gesture-test
```

C++ 测试运行固件实际使用的解析器和手势状态机，覆盖帧分段、异常后恢复、参数边界、按住到释放的事件顺序和报告失败后的清理。Python 测试覆盖握手、拒绝错误设备、超时与不重发、连续会话、类型化接口，并在类 Unix 上用伪终端通过真实 pySerial 驱动验证通信。GitHub Actions 同时编译 ESP32-S3 固件。

## 实板回归步骤

设置环境变量可运行串口实板冒烟测试。它检查重复切换、就绪回复、无效指令和串口恢复，结束时尝试恢复起始模式。串口需空闲，从其他窗口关闭正在占用串口的客户端。

```bash
port='<UART 设备路径>'
HID_BRIDGE_PORT="$port" python -m pytest -q tests/test_board.py
```

在 Windows PowerShell 中，将 `COM5` 换成实际端口。

```powershell
$env:HID_BRIDGE_PORT = "COM5"
python -m pytest -q tests/test_board.py
Remove-Item Env:HID_BRIDGE_PORT
```

1. USB 模式确认目标识别且 `STATUS` 就绪。观测键盘按下与释放、鼠标移动、点击按下与释放。
2. 切换 BLE。确认没有 BLE 主机连接时，`STATUS` 返回等待，输入命令返回 `ERR HID_SEND`。
3. 配对后重复第 1 步的键鼠观测。确认当前输出经 BLE 到达。
4. 切回 USB，再切回 BLE，检查既有配对重连。若重新配对或主机迁移，记录主机系统和配对流程。
5. 给固件发送越界参数、超长帧、无效命令。错误后验证下一条 `PING` 或 `STATUS` 仍可正常处理。
6. 打开只用于验收的界面，按 [鼠标坐标验收](gestures.md#验证目标设备) 和 [触屏验收](gestures.md#ble-触屏) 验证所需模式的落点、手势和应用行为。
7. 若用例依赖安卓导航或音量控制，在每种传输模式下查询 `ANDROID_STATUS`，逐个验证所需 [系统键](android-keys.md) 的界面或音频响应。

串口 ACK、配对状态、目标应用收到事件是三个独立的验收证据。通过一种主机的测试后，仍需在目标车机或台架上复测。

## 排查串口与 HID 连接

- 串口仍可枚举但 `PING` 超时，先确认使用的是可传输数据的 UART 线，尝试直连电脑并重新打开串口。若系统报告 USB 传输错误，先用另一根线或另一个 USB 端口做对照。
- `PING` 正常而 `SCREEN_STATUS` 返回 `OK SCREEN_WAITING`，检查输出模式及目标 HID 连接状态。等目标连接后再发送手势。
- 指令超时后，先查看目标界面再考虑重试。应答丢失时，动作可能已经执行。
