# 串口协议与 Python API

简体中文 · [English](protocol.en.md)

## 帧格式

使用 USB 转 UART 口，默认 115200 baud、8N1、无流控。请求是 1 至 63 个可打印 ASCII 字符，以 LF 或 CRLF 结束。指令和键名区分大小写。每发一条先等待一行回复，再发送下一条。过长或含不可打印字节的行会丢弃至下一个 LF，并返回 `ERR LINE`。CR 仅可作为末尾 CRLF 的一部分。空行或仅含空格的行返回 `ERR COMMAND`。启动提示 `READY ESP32_HID_BRIDGE 1` 可能出现在握手前。

先发 `PING` 确认回复为 `OK ESP32_HID_BRIDGE 1`。响应为 `OK <结果>` 或 `ERR <错误码>`。BLE 模式首次初始化需要额外时间，调用方可为切换命令设置更长的回复超时。

| 请求 | 说明 |
| --- | --- |
| `PING` | 识别固件和协议版本 |
| `INFO` | 当前模式，回复 `OK MODE USB`、`OK MODE BLE` 或 `OK MODE BLE_TOUCH` |
| `STATUS` | `OK HID_READY` 表示就绪，`OK HID_WAITING` 表示等待主机 |
| `MODE USB` / `MODE BLE` / `MODE BLE_TOUCH` | 切换输出，回复 `OK MODE <模式>`。同一模式可重复选择 |
| `KEY <键> [修饰位]` | 按下并释放。键名见下文 |
| `MOVE <dx> <dy>` | 相对位移，正值通常为右、下 |
| `CLICK [LEFT\|RIGHT\|MIDDLE]` | 按下并释放鼠标键，默认左键 |
| `SCROLL <纵向> [横向]` | 发送相对滚动报告，默认横向为 0 |
| `RELEASE` | 尝试释放键盘、鼠标以及尚未释放的坐标手势与系统键 |
| `SCREEN_STATUS` | 查询当前模式的绝对鼠标或触屏报告是否可用，回复 `OK SCREEN_READY` 或 `OK SCREEN_WAITING` |
| `ANDROID_STATUS` | 系统键报告通道，返回 `OK ANDROID_READY` 或 `OK ANDROID_WAITING` |
| `ANDROID <key>` | 按下并释放 [安卓系统键](android-keys.md)，如 `ANDROID BACK` |
| `POINT <x> <y>` | 绝对定位，无按键报告 |
| `TAP <x> <y>` / `DOUBLE_TAP <x> <y>` | 单击、双击 |
| `LONG_PRESS <x> <y> [duration_ms]` | 长按，默认 1000 ms |
| `SWIPE <x1> <y1> <x2> <y2> [duration_ms]` | 按住后直接滑动，默认 500 ms |
| `DRAG <x1> <y1> <x2> <y2> [duration_ms]` | 起点先按住再移动，默认总时长 1000 ms |
| `PINCH <a1x> <a1y> <a2x> <a2y> <b1x> <b1y> <b2x> <b2y> [duration_ms]` | 将触点 A、B 从各自起点同步移动到终点。默认 500 ms，范围 1–5000 ms，仅 `BLE_TOUCH`。两指起点要分开，终点也要分开 |
| `TOUCH_STREAM` | 探测实时触控支持。BLE_TOUCH 下返回 `OK TOUCH_STREAM` |
| `TOUCH_DOWN <x> <y>` / `TOUCH_MOVE <x> <y>` / `TOUCH_UP <x> <y>` | 按下、移动或释放同一个 BLE 触点 |

位移及滚动每轴范围为 −127 至 127，可用十进制或带 `0x` 前缀的十六进制。键名包括 `A`–`Z`、`0`–`9`、`F1`–`F24`、`ENTER`、`ESC`、`BACKSPACE`、`TAB`、`SPACE`、`HOME`、`END`、`PAGEUP`、`PAGEDOWN`、`DELETE`、`UP`、`DOWN`、`LEFT`、`RIGHT`。也可用键盘页 HID Usage ID，范围为 4 至 `0xA4`，例如 `KEY 0x04`。单字符数字按数字键处理。键名描述物理键，输入字符取决于目标的键盘布局。

原始串口坐标为 0–32767 的 HID 逻辑坐标。CLI 使用 `--screen WIDTH HEIGHT` 时，以及 Python 的 `bridge.screen(width, height)` 接口，参数为屏幕像素。有关映射、时长和兼容性，见 [坐标手势](gestures.md)。

修饰位用整数 0–255，位 0–7 依序是左 Ctrl、Shift、Alt、GUI 和右 Ctrl、Shift、Alt、GUI。例如 `KEY A 0x02` 为左 Shift 加 A。

`OK HID_SENT` 表示 USB 报告传输成功，或 BLE 协议栈接受了通知。应用是否消费输入需要从目标侧观测。USB 模式下，三个状态指令都查询同一个 HID 端点。两种 BLE 模式都要求恰好有一条已加密连接。鼠标模式下，`STATUS` 检查键盘与相对鼠标报告订阅，`SCREEN_STATUS` 检查绝对位置与鼠标按键报告订阅，`ANDROID_STATUS` 检查 Consumer Control 报告订阅。按键与点击会在释放失败时有限次补发中性报告。

| 错误 | 含义 |
| --- | --- |
| `ERR LINE` | 行太长或存在无效字节 |
| `ERR COMMAND` | 未知指令 |
| `ERR ARGUMENT` | 参数缺失、格式错误或键名无效 |
| `ERR RANGE` | 参数超出范围 |
| `ERR BLE_START` | BLE 初始化或广播启动失败 |
| `ERR MODE` | 当前模式不支持此指令 |
| `ERR HID_SEND` | 端点未就绪、报告发送失败，或 `TOUCH_MOVE` 没有可更新的活动触点 |

超时时，输入可能已经执行。Python 客户端关闭串口并抛出 `TimeoutError`，不会自动重发。重连前先核对目标状态。若系统键或坐标手势返回 `ERR HID_SEND`，必要时重连原目标并尝试 `RELEASE`，再切换传输模式。

`BLE_TOUCH` 下，`STATUS` 检查键盘订阅，`SCREEN_STATUS` 检查触屏报告订阅。此模式的坐标手势发送触点事件，`POINT`、`MOVE`、`CLICK`、`SCROLL` 返回 `ERR MODE`。切换 BLE 模式前，在目标端忘记旧配对。

## 实时触控

实时触控由固件 0.6.0 引入。进入 `BLE_TOUCH` 后，先发 `TOUCH_STREAM` 探测支持，再用 `SCREEN_STATUS` 确认目标已订阅触屏报告。以下是使用 `--screen 1920 1080` 时的一段示例，调用方应等待每条回复后立即发下一条。

```text
TOUCH_DOWN 960 540
TOUCH_MOVE 1100 540
TOUCH_UP 1100 540
```

按住期间每隔不到 1.5 秒发送一次 `TOUCH_MOVE`，可在坐标不变时用当前位置续期。坐标未变时只续期。达到 1.5 秒没有更新，固件会尝试释放触点。若释放报告发送失败，固件会继续重试。

确定触点已过期时，等待 `SCREEN_STATUS` 就绪，再用新的 `TOUCH_DOWN` 开始下一次手势。正常结束用 `TOUCH_UP`。需要清理所有输入时可发 `RELEASE`。Python 客户端用 `screen.supports_touch_stream()` 探测功能，用 `screen.touch(phase, x, y)` 发送阶段，`phase` 可取 `"down"`、`"move"`、`"up"`。

## Python API

| 方法 | 行为 |
| --- | --- |
| `HidBridge(port, *, baud=115200, timeout=3, settle=0.7)` | 创建客户端。进入上下文时打开 UART 和校验固件标识 |
| `set_mode("USB")` / `set_mode("BLE")` / `set_mode("BLE_TOUCH")` | 切换传输 |
| `is_ready()` | 返回 `STATUS` 报告的就绪状态。`BLE_TOUCH` 下只检查键盘，触屏应查询 `screen.is_ready()` |
| `send(command, *, timeout=None)` | 发送原始请求并返回完整 `OK …` 响应，可单独指定本条的回复超时 |
| `key(usage, modifiers=0)` | 发送键名或整数 HID Usage ID |
| `move(x, y)` / `click(button="LEFT")` | 鼠标移动、点击 |
| `scroll(vertical, horizontal=0)` / `release()` | 滚动、发送中性报告 |
| `android_ready()` / `android_key(key)` | 查询或发送 [安卓系统键](android-keys.md) |
| `screen(width, height)` | 创建 [像素坐标接口](gestures.md#python-接口) |

设备错误抛出 `BridgeError`，输入格式错误抛出 `ValueError`，串口问题抛出 pySerial 的 `SerialException`，超时抛出 `TimeoutError`。同一会话内请求与响应串行化，端口由一个进程独占。
