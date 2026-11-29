# 智能座舱测试与车机兼容性

简体中文 · [English](cockpit-testing.en.md)

ESP32-S3 为车机 HMI 提供可重复的键鼠与触屏**激励**。通过独立链路**观测**车机屏幕、声响应或测试日志，按用例定义的可见状态或反馈做**判定**。

| 场景 | 激励 | 观测与判定示例 |
| --- | --- | --- |
| 菜单或页面导航 | `TAP` 或方向键加确认键 | 指定页面打开，或目标控件获得焦点 |
| 应用或媒体列表 | `SCROLL`，或在验证过的界面使用 `SWIPE` | 列表向预期方向移动，目标条目出现 |
| 搜索框或测试文本框 | `KEY` 序列 | 显示预期字符，键盘布局与测试预设一致 |
| 长按或拖放 | `LONG_PRESS`、`DRAG` | 显示预期菜单，或控件移动到预期位置 |

车机支持 HID 输入并不说明它提供画面或音频导出接口。可用摄像头观测屏幕、麦克风观测音效，或使用台架授权的画面、音频、应用日志采集链路。`OK HID_SENT` 只反映报告传输结果，功能和响应时间需用目标侧证据判定。

## 先用普通键鼠验证车机

在车辆驻车或隔离台架上，选择无车辆控制副作用的测试页面。记录车机型号、软件版本、目标屏、应用、端口或蓝牙模式。

| 检查 | 操作 | 通过条件 |
| --- | --- | --- |
| USB HID | 将已知可用的有线 USB 鼠标直接插到车机的数据口。可通过车机手册查找支持 USB 主机模式的端口 | 目标屏的指针移动，点击和滚轮在目标应用生效。用例依赖键盘时，接普通 USB 键盘单独验证测试文本框 |
| BLE HID | 将明确支持 BLE HID 直连的鼠标置于配对模式，再从车机设置查找、配对并连接 | 车机能发现并配对鼠标，指针移动、点击和滚轮在目标应用生效。用例依赖键盘时，用普通 BLE HID 键盘单独验证 |
| 车机输出观测 | 在目标屏切换测试页面，或触发已知测试音效，同时检查观测相机或授权采集路径 | 能看清页面、控件和状态变化，或能录到预期声音。做响应时间测试时记录可关联的激励与观测时间 |

USB 供电、识别 U 盘或手机投屏仅证明各自的功能。蓝牙电话、音乐、经典蓝牙 HID，以及经 2.4 GHz USB 接收器连接的鼠标，都不能替代 BLE HID 基线。双模鼠标需要切到 BLE 配对模式。 [Android USB 主机说明](https://developer.android.com/develop/connectivity/usb/host) · [Bluetooth HID over GATT 规范](https://www.bluetooth.com/specifications/specs/hid-over-gatt-profile-1-0/)

Android 输入框架支持标准 HID 键鼠。Android Automotive 兼容性要求与设备类别、端口和能力相关，仍需验证具体车型、软件版本、端口和应用。仅凭 Android 或蓝牙标识，无法确认车机接受 BLE 键鼠或绝对坐标。 [AOSP 输入框架](https://source.android.com/docs/core/interaction/input) · [Android 16 兼容性定义](https://source.android.com/docs/compatibility/16/android-16-cdd)

台架已授权 ADB 调试时，可辅助查看系统输入设备和目标显示映射，验收仍以车机实际输入与界面反馈为准。 [AOSP 输入事件诊断](https://source.android.com/docs/core/interaction/input/getevent) · [AOSP 多屏输入路由](https://source.android.com/docs/core/display/multi_display/input-routing)

## 接入桥接板并记录判定

1. **开启串口会话**。测试电脑接开发板的 USB 转 UART 口。若用例使用像素坐标，启动时带上 `--screen WIDTH HEIGHT`，传入目标显示屏的逻辑尺寸。 [启动会话与选择模式](../README.md#按屏幕坐标操作)
2. **选择模式并验证落点**。按下表连接或配对，在同一会话中查询状态。接入前选好安全测试页。BLE 键鼠基线只覆盖键鼠输入，使用触屏时也要验证车机接受触屏报告并路由到目标屏。
3. **逐项验证手势**。在目标应用确认点击、双击、长按、滑动和拖拽的实际效果。测试依赖双指缩放或实时触控时，在 `BLE_TOUCH` 下追加验证。 [触屏手势与实时触控](gestures.md#ble-触屏)
4. **按需验证键盘**。`STATUS` 返回 `OK HID_READY` 后，在测试文本框发送 `KEY A`，观察目标显示的字符。
5. **按需验证安卓系统键**。查询 `ANDROID_STATUS` 并逐项观测所需按键在目标侧的实际效果。 [安卓系统键兼容性](android-keys.md#目标兼容性)
6. **记录结果**。按所选模式记录连接或配对、键盘、相对鼠标、坐标落点、各项手势、所需系统键及画面或声音观测。每项标记通过、失败或未测，注明显示屏、应用和传输模式。将目标侧确认过的动作纳入自动化用例。

| 模式 | 连接方式 | 输入及落点验证 |
| --- | --- | --- |
| `MODE USB` | 开发板的 USB/OTG 口接车机已验证的数据口 | `STATUS` 就绪后发 `MOVE 30 0`、`CLICK LEFT`。`SCREEN_STATUS` 就绪后用 `POINT` 检查多处落点 |
| `MODE BLE` | 配对 **ESP32 HID Bridge** | 与 USB 键鼠验证相同 |
| `MODE BLE_TOUCH` | 配对 **ESP32 HID Touch** | `SCREEN_STATUS` 就绪后，用 `TAP` 点击分布在目标屏不同位置的可见测试控件，观察控件响应 |

若车机无法发现或配对参考 BLE 鼠标，核对车机是否支持 BLE HID 主机。若已配对但没有指针，在已知支持鼠标的界面检查焦点和目标显示面。若指针到达终点但控件没有响应，分别记录位置与应用反馈，按目标应用实际支持的输入方式编排用例。 [配置与配对](setup-and-testing.md) · [坐标映射与手势](gestures.md)
