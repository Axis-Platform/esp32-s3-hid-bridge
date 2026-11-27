# 智能座舱测试与车机兼容性

简体中文 · [English](cockpit-testing.en.md)

ESP32-S3 为车机 HMI 提供可重复的键鼠**激励**。通过独立链路**观测**车机屏幕、声响应或测试日志，按用例定义的可见状态或反馈做**判定**。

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
| BLE HID | 将明确支持 BLE HID 直连的鼠标置于配对模式，再从车机设置查找、配对并连接 | 车机能发现、配对，并在目标屏移动指针和点击。用例依赖键盘时，用普通 BLE HID 键盘单独验证 |
| 车机输出观测 | 在目标屏切换测试页面，或触发已知测试音效，同时检查观测相机或授权采集路径 | 能看清页面、控件和状态变化，或能录到预期声音。做响应时间测试时记录可关联的激励与观测时间 |

USB 供电、识别 U 盘或手机投屏仅证明各自的功能。蓝牙电话、音乐、经典蓝牙 HID，以及经 2.4 GHz USB 接收器连接的鼠标，都不能替代 BLE HID 基线。双模鼠标需要切到 BLE 配对模式。 [Android USB 主机说明](https://developer.android.com/develop/connectivity/usb/host) · [Bluetooth HID over GATT 规范](https://www.bluetooth.com/specifications/specs/hid-over-gatt-profile-1-0/)

Android 输入框架支持标准 HID 键鼠。Android Automotive 兼容性要求与设备类别、端口和能力相关，仍需验证具体车型、软件版本、端口和应用。仅凭 Android 或蓝牙标识，无法确认车机接受 BLE 键鼠或绝对坐标。 [AOSP 输入框架](https://source.android.com/docs/core/interaction/input) · [Android 16 兼容性定义](https://source.android.com/docs/compatibility/16/android-16-cdd)

台架已授权 ADB 调试时，可辅助查看系统输入设备和目标显示映射，验收仍以车机实际输入与界面反馈为准。 [AOSP 输入事件诊断](https://source.android.com/docs/core/interaction/input/getevent) · [AOSP 多屏输入路由](https://source.android.com/docs/core/display/multi_display/input-routing)

## 接入桥接板并记录判定

1. **接线或配对**。测试电脑接板子的 UART 口。USB 模式将 OTG 口接到验证过的车机端口。BLE 模式在同一串口会话发 `MODE BLE`，再从车机配对 `ESP32 HID Bridge`。
2. **验证基础输入**。`STATUS` 返回 `OK HID_READY` 后发 `MOVE 30 0` 和 `CLICK LEFT`。需要键盘时，在测试文本框发 `KEY A`。从目标车机观测结果。
3. **验证绝对定位**。使用实际屏幕尺寸启动 `--screen WIDTH HEIGHT`。查询 `SCREEN_STATUS`，就绪后用 `POINT` 检查中心及相隔较远的点。落点与屏幕均正确时再发坐标手势。
4. **逐项验证手势**。在目标应用确认点击、双击、长按、滑动和拖拽的实际效果。普通鼠标基线验证相对位移和按键，`POINT` 验证绝对定位。应用对手势的处理需要单独确认。
5. **记录结果**。分别记录连接或配对、相对鼠标、键盘、绝对定位、各项手势、画面或声音观测。每项标记通过、失败或未测，注明显示屏、应用和传输模式。将目标侧确认过的动作纳入自动化用例。

若车机无法发现或配对参考 BLE 鼠标，核对车机是否支持 BLE HID 主机。若已配对但没有指针，在已知支持鼠标的界面检查焦点和目标显示面。若指针到达终点但控件没有响应，分别记录位置与应用反馈，按目标应用实际支持的输入方式编排用例。 [配置与配对](setup-and-testing.md) · [坐标映射与手势](gestures.md)

## Android 平板参考实测

一台 Android 13 平板通过了 BLE 配对、A 键输入和相对鼠标移动。两次 `POINT` 坐标往返均收到固件发送成功应答，目视未看到指针跳转。

随后用 ADB 观测，键鼠激励仍由 ESP32 经 BLE 发出。对同一鼠标输入节点，前后两次相对位移均产生内核 `EV_REL/REL_X/REL_Y` 和 Android 分发的 `MotionEvent`。夹在中间的两次 `POINT` 均产生 `EV_ABS/ABS_X/ABS_Y`，数值与指令一致，Android 分发记录中未出现对应鼠标移动。系统将该设备分类为外接鼠标并使用 `Cursor Input Mapper`。这一结果与 AOSP 的相对鼠标映射机制一致。 [AOSP 鼠标输入映射实现](https://android.googlesource.com/platform/frameworks/native/%2B/ffb977f389/services/inputflinger/reader/mapper/CursorInputMapper.cpp)

对这台 Pad，可使用本次已验证的 A 键与相对鼠标位移。坐标手势依赖正确的 `POINT` 落点，应继续标为未通过验收。该结果只适用于本次平板、系统版本和 BLE 路径，车机仍需单独验证。
